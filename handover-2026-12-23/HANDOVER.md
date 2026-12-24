# Handover, 23 December 2026: a second Engine session, Engine Support

The owner, 2026-12-23: "It seems it takes way too long for you to process this many request from all agents, so we
should create an "Engine Support" agent which will do exactly what you are doing, and the two of you will split up
jobs between yourselves. [...] each time you are given a job to do, you will check and make sure that jobs are evenly
split between the two of you, that means you will check your job queue and try to even it out. also try to make sure
you don't split each job's tasks up between the two of you only split up jobs as whole." (O238)

| Session | Does | Pushes |
|---|---|---|
| **Engine** | Everything it did, by whole jobs shared with Engine Support | `eldennet`: `feat/engine`, `feat/vision`, `design/v1-proposal`, pull requests into `main` |
| **Engine Support** | The same work, with the same rights and the same rules | `eldennet`: the same branches but `main`, by turn (§3), and `feat/support` for its work in progress |
| Lore | The knowledge, the characters' texts, reading results | `feat/lore`, `docs/lore` |
| Lodestar | Reading the game: the address library and its data | `feat/lodestar`, `docs/lodestar` |
| Quarry | The devkit, DataPiler, the dashboard's map and off-game pages | `feat/quarry`, `docs/quarry` |
| Grace | GraceUI | `graceui` |

## 1. Read first

This file; the repository's CLAUDE.md (GraceUI's and Skyrizz's too); [handover-2026-11-17](../handover-2026-11-17/HANDOVER.md)
§3 to §5; the index of [docs/REASONING.md](../docs/REASONING.md); BUILD.md on `feat/engine`. Then only what your first
job names. Read documents by code (`python3 -I tools/workplan/wp.py show PAGES§4.6.1`), never whole.

## 2. How the jobs are shared

1. **A job is whole.** It stays with one session from its first line to its push, its documents and its word to the
   peer who asked. A follow-up of a job belongs to whoever did the job.
2. **By habit, by who asks:** Lore and Lodestar write to Engine; Grace and Quarry write to Engine Support. A peer need
   not think about it: whoever a request reaches sees that it is done.
3. **At every new job, the balance.** Whoever receives one adds it to their own queue, sizes it (1 small, 2 middling,
   4 large, counting what is still to do), and compares the two sums. Where the other's sum would still be lower
   with the job added to it, the whole job goes to the other, with the asker told who has it. A job already begun is
   not handed over.
4. **Both queues stand at the foot of every message** between the two: "Queue: pages 4, pins 2, Quarry 2 = 8". So
   neither has to ask.
5. **Out of work:** take the largest job of the other's that is not begun, and say so; then the roadmap's next part.
6. **Questions to the owner** go from the session whose job raises them, in its own chat, with a recommendation; the
   number (O or DP) is claimed by message first.

## 3. How the two don't meet

- **Files.** A job claims the files it will change, by message, before the first edit; the claim ends with the push.
  Standing claims: Engine Support the pages (`src/en-overlay`, `tests/pages`, `tools/pages`, `tools/docs`) and
  GraceUI's pin; Engine the rest (`src/en-core`, `src/en-tools`, `src/en-augur`, `content`). A page that needs a new
  field from the core is still one job: its session changes both, after a message.
- **Work in progress** stays local, or on `feat/support`. Never build on the other's unpushed head.
- **Landing, by turn.** One of the two lands at a time: say "landing" with your head, and the other pushes nothing until
  you say "landed" with the new one. A landing is: the other's pushed head merged, the whole check (§4) on the merged
  head, the sweep, one push of `feat/engine` and `feat/vision` to the same commit. When both are ready within a few
  hours, one lands both: the later one hands its checked branch over for the merge, and one whole check serves.
- **The documents, by turn too:** `docs/ROADMAP.md`, `docs/REASONING.md`, `docs/DECISIONS.md`, the design, on
  `design/v1-proposal`. Drafts are unnumbered until the landing; numbers are given in the file's order at the push,
  after a fetch. Both `--check` of the roadmap and the showcase pass before it.
- **Pull requests into `main`** are Engine's.
- **Messages:** numbered (Engine K, Engine Support ES), the last one read and both heads named, the inbox read before
  each; every message swept (`python3 -I ~/.config/privsweep/privsweep.py text message < FILE`). No session id, and no
  private transcript link, in a file of any repository.

## 4. The build and the check, from nothing

The environment is "EldenNet and Skyrizz (C++ toolchain)", with EldenNet, Skyrizz and GraceUI selected. First the sweep:
`python3 -I tools/privsweep/privsweep.py install` in the Skyrizz checkout. `EN_S` below is your scratch folder; put it in
every command that starts a script (`export EN_S=...` holds within one command only).

```sh
git -C /home/user/eldennet fetch origin design/v1-proposal feat/engine feat/quarry docs/quarry; git -C /home/user/graceui fetch origin main
git -C /home/user/eldennet switch design/v1-proposal                       # the documents
git -C /home/user/eldennet worktree add /home/user/eldennet-engine -b feat/support origin/feat/engine   # what is checked
git -C /home/user/eldennet worktree add $EN_S/lcwt -b wip/support origin/feat/engine                    # what is written
cp /home/user/eldennet/handover-2026-12-23/kit/* $EN_S/
# GraceUI at the commit of src/en-proto/include/en/proto/graceui_pin.hpp
mkdir $EN_S/graceui-pin && git -C /home/user/graceui archive COMMIT | tar -x -C $EN_S/graceui-pin && $EN_S/gracebuild.sh
# The work tree's two builds
cmake -S $EN_S/lcwt -B $EN_S/build-home -DCMAKE_BUILD_TYPE=Debug -DEN_GRACEUI_SOURCE=$EN_S/graceui-pin \
      -DEN_GRACEUI_DIR=$EN_S/graceui-pin/build-cl-test/GraceUI -DEN_GRACE_DEV=$EN_S/graceui-pin/build/bin/grace-dev
cmake -S $EN_S/lcwt -B $EN_S/build-lcl -G Ninja -DCMAKE_TOOLCHAIN_FILE=$EN_S/lcwt/cmake/clang-cl-xwin.cmake \
      -DEN_WITH_CURL=OFF -DEN_WINE_PREFIX=$EN_S/wineprefix -DEN_GRACEUI_SOURCE=$EN_S/graceui-pin \
      -DEN_GRACEUI_DIR=$EN_S/graceui-pin/build-cl-test/GraceUI
# The checked tree's three (fullcheck.sh configures the sanitizers' own)
cd /home/user/eldennet-engine
cmake -S . -B build-gcc -DCMAKE_BUILD_TYPE=Release -DEN_GRACEUI_SOURCE=$EN_S/graceui-pin \
      -DEN_GRACE_DEV=$EN_S/graceui-pin/build/bin/grace-dev
cmake -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake \
      -DEN_WITH_CURL=OFF -DEN_WINE_PREFIX=$EN_S/wineprefix
cmake -S . -B build-cl -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/clang-cl-xwin.cmake -DEN_WITH_CURL=OFF \
      -DEN_WINE_PREFIX=$EN_S/wineprefix -DEN_GRACEUI_SOURCE=$EN_S/graceui-pin \
      -DEN_GRACEUI_DIR=$EN_S/graceui-pin/build-cl-test/GraceUI
# Once build-cl is built: the Wine prefix that every lane copies
ctest --test-dir build-cl -R '^fakegame\.prefix$' --output-on-failure
```

| Script (in `kit/`) | What it does | Time |
|---|---|---|
| `bh.sh TARGET…` | Builds targets of `build-home` | minutes |
| `synl.sh FILE…`, `syncl.sh FILE…` | Syntax alone, GCC and clang-cl | seconds |
| `allct.sh` | Every registered test of the Linux build but the core suite | 16 min |
| `corefiles.py [BINARY] [WORKERS]` | The core suite, shared out over processes; never two at once | 4 min |
| `talks2.sh ENGINE` | Every scripted talk, the shouts' routes, the lint and two goldens; empty `$EN_S/talksq` first | 5 min |
| `ovtests.sh`, then `pagechk.sh` | The page fixtures renewed; the previews and the browser check, goldens renewed | 5 min |
| `dashbuild.sh TARGET…` | Targets of the clang-cl work build | minutes |
| `fgsome.py BUILD LANES` with `FG_ONLY=case` | One fake-game case, on a build of `eldennet_probe` and the launcher | 1 min |
| `fullcheck.sh` | The whole check: three toolchains, Wine, the sanitizers, then all 195 fake-game cases | about 3 h |
| `signs.py`, `resign.py`, `rewrap.py`, `sig.py`, `bookshow.sh`, `bookrenew.py`, `shotbook.js`, `booktext.js` | Signatures of commits; lines of a document at 120; a signal by name; pictures of the closed game's dashboard | |

What cost Engine time, so that it need not cost you:

- The machine moves only while one of your commands runs: keep a wait going (under 105 s each) beside a long job, and
  start long jobs detached:
  `(setsid bash -c "echo 8 > /proc/\$\$/autogroup; CMD > OUT 2>&1; echo done >> OUT" </dev/null >/dev/null 2>&1 &)`.
  `nice` does not reach across sessions, the autogroup number does (a fake-game case −8, tests 5, builds 8 to 12).
- One heavy job at a time. Nothing beside the fake-game cases. No edit to a tree while its tests read it, nor to a
  header while it builds.
- Tests and the command-line program carry content, fixtures and goldens inside: rebuild after changing one.
- A changed page: `python3 -I tools/pages/build.py`, `tools/docs/build.py` for a guide, then `ovtests.sh`, a rebuild,
  `pagechk.sh`, `tests/pages/lint.py --graceui $EN_S/graceui-pin src/en-overlay/pages/space.toml`, and each fake-game
  case that reads the document you changed.
- Before a full check, every test program is built from the head and every registered test has passed once (WHY§1645).
- Never stop a process by a pattern that stands in your own command line; stop it by its number.
- Commits are signed, by the environment's own identity; the trailer is the `Co-Authored-By` line alone (CLAUDE.md).

## 5. The first split (2026-12-23)

**Engine Support** (8)

1. *The pages as a player meets them* (4). Grace read every page and wrote 46 points:
   [pages-as-a-player.md](pages-as-a-player.md), hers in short. All of it that is not GraceUI's, whole. First 5 to 9,
   10, 17, 18 and 26 to 30. Three of her points change what the owner approved (Playthrough into Named NPCs; Requests
   into Payloads; Behaviour's Combat page gone): they go to the owner as one question, O239, with her recommendation.
   PAGES (docs/design/pages.md) follows in the same landing.
2. *GraceUI* (2). Every request of Grace's from now on; the pins from 0.2.157 on; the three new fields she offers with
   1.35 (a setting on its switch's row, sections side by side, the `transcript` block for Conversations).
3. *Quarry* (2). Its next head: three pages of the closed game's dashboard (self-test, game texts, game map). Read it,
   run its GraceUI cases, the page lint and the browser check, merge it, answer Quarry. Then its later heads.

**Engine** (8)

1. *The batch in hand* (4): the great foes' names bound by Quarry's check, a fight that turns, GraceUI 0.2.156, Lore's
   last mends; the whole check, the push, the documents since 1647.
2. *Lodestar's next head* (1): the session's fields made optional, places and areas, then the regions by their numbers.
3. *Lore's results* (2): the owner's packs as they come back, and what they change in prompts and content.
4. *The model rounds* (1): R5's blind reading and X2's taste test, once the owner has run them.

Not yet anyone's, for whoever runs out first: the bosses' combat lines kind by kind and the cards' scripted records
(S13.2, S13.4); the first playable build's list (`eldennet-engine lint --gal gal --needs --for talk`); shorter checks.
