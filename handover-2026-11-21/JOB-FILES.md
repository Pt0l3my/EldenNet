# Job files: a focused job as data (accepted by Engine, 2026-12-22)

Status: Engine accepted the form with four additions (K315), which are written in below and marked. Nothing of it is
built: it comes after package 50 has gone out, with section 7 as its proof and one full verification. It asks for no
new kind of reading.

## 1. Why

The owner wants less time between packages without weaker data (2026-12-22: "proper data gathering and research is
still priority, so don't do anything that deteriorates the packs and the chance of getting the data we need"). A full
verification takes about five hours. A focused job made of readings the program already has differs from another job
in a few tables only, so it need not be new code. K303 (8) already says it: a change to one start file is a dry run
of that job. This draft makes a whole job such a file.

## 2. What differs between the four jobs of package 50 today

| What | Where it lies now | In a job file |
|---|---|---|
| The steps on the panel, their waits and presses | `en-launcher/src/tasks.cpp`, a function a job | `[[step]]` |
| The number of marks | `en-proto`'s `job_marks` | counted from the steps, never written |
| The output folder | `en-proto`'s `job_folder` | made from the job's id: `job-<id>` |
| The tape's own roots | `probe_read.cpp`'s `job_roots` | `[[watch]]` |
| The two readers that begin at the title (tables, small numbers) | `make_job_seeks` | `[seek]` |
| What the panel says of a step ("gathered" or not) | the job part of the gather verdict | `expect` on a step |

Everything else is the same for every job and stays code: the foes watch, the shared roots of the narrow tape, the
name guard, the tape's scrub, the pictures and their rules, the report's checker, the backup, the offline start.

## 3. The form

TOML, read by en-gal's reader, which the launcher and the DLL both link already. One reader for both, so that they
cannot understand a file differently. An invented example:

```toml
schema = 1
id = "place-2"                 # a-z, 0-9 and "-", at most 24; the folder is job-place-2
what = "the place, again"      # our own words, for JOBS.json and the start file

[seek]
small = ["menus", "hud"]       # the watch of small numbers, from the title on
tables = false                 # the walk of the two stores of tables

[[watch]]                      # read at every look, beside the shared roots
object = "menus"
from = 0x0
span = 0x1000

[[step]]
do = "Load your usual character"
detail = "When you can move, press Pause."
button = "I am in the world"
expect = ["looks"]

[[step]]
wait = 15
title = "Stand still"
```

- `do` is a step the tester confirms with a mark; `wait` is a timed one, with a mark only where it says `mark = true`.
  The title wait before the first step and the closing step after the last are put there by the program.
- `object` is a label of a closed list: the objects the round names or the layout places today (`menus`, `hud`,
  `loading`, `game_state`, `world_clock`, `talk_record`, `save_data`, `sheet`, `player`, `parts`). A label that is on
  the list but not placed in this build is a line in the log and a "not gathered", as now.
- Each label carries in code its own greatest extent (K315, a): `from` + `span` lies inside it, or the file is
  refused. The limits of section 4 are totals, and without one for each label a file could walk past its object.
- Each label carries in code the ranges that are never written (K315, b), since an object may hold a name (the
  player's, a save slot's). A watch across such a range is cut there, and the report counts the cuts. This stands
  beside the name guard and the scrub, which work as before.
- `expect` is a closed list of questions the round can answer while the tester still plays:
  - `looks`: the tape read this step's span.
  - `changed`: a `[[watch]]` of the job, named by its place in the file, read differently after this step than before.
  - `line`: a line's number was met.
  - `bar`: a foe's bar came up.

`expect` is the part that helps the data and not only the pace: a step that gathered nothing says so on the panel at
once, so it can be done again in the same sitting. A "not gathered" never stops the job and never takes a mark away:
it only offers the step again (K315).

## 4. What a job file can never ask for

- An address, an offset into code, a pattern, a class name or a process. Objects are labels; `from` and `span` count
  inside a labelled object.
- A write, a call, a hook, a key press, a network use, another program. There is no operation for any of these.
- A path. The folder comes from the id.
- Text of the game. The readers behind the labels keep the rules they have (no string byte, no byte of a row).
- Anything about safety: the name guard, the scrub, the pictures' rules (K264, K268, K279), the offline start. They
  have no key, so a file cannot even name them.
- More than the program's limits. A file may ask for less. The limits stay in code: roots, bytes a look, the tape's
  512 MB, 15 marks, the pictures' caps.

## 5. Refusal

The whole file is refused, before the game is started, for: a schema other than 1; a key, a label or an `expect` that
is not on its list; a value outside its limits or its label's extent; `sheet` or `save_data` where the start file
does not carry `--allow-sheet` (section 9); two `[[watch]]` of one object that overlap; more than 15 marks; a
step's text over its length; bytes that are not printable ASCII; a file over 32 KiB. The message gives the line and
the rule. The DLL reads the file again by itself and refuses by the same reader: then the round does not start.

The start file passes the file's SHA-256, `JOBS.json` carries the same, and the launcher compares. The report records
the hash, so that the data can always be laid beside the exact job it came from.

One id, one file (K315, c): where `job-<id>` already holds data of a file with another SHA-256, the launcher refuses
and says so. A rerun of the same file adds to the folder: the first run's files stay as they are and each rerun writes
into a folder of its own inside (`again-1`, `again-2`), so that a second try never costs the first; the summary sent
back names which run each file came from (K326). (Package 50 still writes over a job's files on a rerun.)

## 6. How the dry run proves a new file

1. `eldennet-launcher.exe --check-job FILE`: the reader alone, in the package's own launcher.
2. One case of the fake game that takes any job file. It runs the package's own programs through the start file's own
   line, with the steps paced, and requires:
   - every step done, and as many marks in the report as the file has;
   - the tape's own roots equal to the file's `[[watch]]` and the shared ones: none missing and none more;
   - looks in every span; every `expect` answered, and answered yes where the fake game plays that event;
   - the tape's checker, the scrub's counts and the report's checker clean;
   - files in the job's folder and nowhere else, and none of the fake game's planted text or names in them. The fake
     game plants a name in every range that is never written (section 3), and no tape may hold it.
3. The package's hashes and the privacy sweep. The step texts are read by the owner, so they pass the sweep and
   Engine's reading as the README does (K315, d): the check of printable ASCII is not enough for that.

The lists prove that the file is understood; the case proves that the job does what the file says. A job that needs
the fake game to play something new (an event it does not have) changes the harness only.

## 7. How the reader itself is proved, once, by a full verification

- The four jobs of package 50 written as files must give the same steps, marks, folders apart, and roots as the
  compiled ones, compared field by field in a test. Only then are the compiled ones removed.
- Each rule of section 5 has a file that breaks it, and each is refused by the launcher and by the DLL.
- A run of cut and changed files (every length, every byte changed) never crashes the reader and never passes with
  more than the limits, under ASan and UBSan.

## 8. What still needs a full verification

A new kind of reading, a new label or a new `expect`; a higher limit; any change to the DLL, the launcher or the tool.

## 9. Engine's rulings on the three questions (K315)

1. The reader lies in en-gal, beside the layout's reader. en-proto keeps the plan number (one new plan, "a job file"),
   and the DLL gets the file's path the way it gets `gal/` now.
2. `expect` is in the first version, with the four above.
3. `sheet` and `save_data` hold the owner's numbers (level, runes, what they carry). A file naming either is refused
   unless its start file also carries `--allow-sheet`, which Lodestar writes only after the owner's word for that
   package.
