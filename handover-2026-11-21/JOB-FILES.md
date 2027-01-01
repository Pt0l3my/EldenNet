# Job files: a focused job as data (accepted by Engine, 2026-12-22)

Status: Engine accepted the form with four additions (K315), which are written in below and marked, and the details of
section 3a (K336). Built on `feat/lodestar` on 2026-12-22; section 7 says what of its proof has passed. It asks for no
new kind of reading.

Where it lies: the files in `tools/spikepkg/jobs/`, the reader in `en-gal` (`job_file.hpp`), the launcher's side in
`job_run.hpp`, the answers to `expect` in `en-shell` (`jobcheck.hpp`), the package in `tools/spikepkg/build.py`.

## 1. Why

The owner wants less time between packages without weaker data (2026-12-22: "proper data gathering and research is
still priority, so don't do anything that deteriorates the packs and the chance of getting the data we need"). A full
verification takes about five hours. A focused job made of readings the program already has differs from another job
in a few tables only, so it need not be new code. K303 (8) already says it: a change to one start file is a dry run
of that job. This draft makes a whole job such a file.

## 2. What differed between the four jobs of package 50

| What | Where it lay, compiled | In a job file |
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
  `loading`, `game_state`, `world_clock`, `talk_record`, `save_data`, `sheet`, `player`, `parts`,
  `near_parts`, `near`). A label that is on the list but not placed in this build is a line in the log and a "not gathered", as now.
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
  - `struck` (since package 57): someone near lost health and lived on.
  - `fewer` (since package 57): the list of `[seek.items]` holds fewer of one of its goods than before, or none.
  - `points:player` and `points:talker` (since package 64 V2; they need `points = true`): the walk of the player's body,
    or of somebody near who can speak, has ended, and its points were followed in this step's span. While a walk may
    still end in the step's time, the panel says nothing of it rather than "Not gathered".

`expect` is the part that helps the data and not only the pace: a step that gathered nothing says so on the panel at
once, so it can be done again in the same sitting. A "not gathered" never stops the job and never takes a mark away:
it only offers the step again (K315). As built, the offer is the row's "Not gathered" while the job goes on, and at its
end the steps that were not gathered by number, with a second run of the job, which costs the first nothing (section
5). Repeating one step inside a run is not built.

## 3a. What the reader does beyond the above

- `[end]`, optional: `title` and `detail` for the closing step, where the program's own words do not fit.
- `changed:N`: N counts the file's `[[watch]]` from 1. A step with a mark and no `expect` is asked `looks`.
- A step's question stays open after its press for the timed waits that follow it, and two seconds more: what a step
  causes may come a moment after the press.
- `names`, in `[seek]` with `tables = true`: one to eight entries of the text's store, in the order EldenNet would
  search them (Engine's K336). The round then reads the sheets of rows that hold the kinds near, and counts for each
  field how many rows hold nothing, a number one of those tables has a string for, or another number. A field is taken
  for the name's only where it stands out: at least eight different numbers, three quarters of its numbers names, and
  twice as many different ones as the next field of any sheet. Where two are close, or none will do, the report gives
  the counts and no value (Engine's K345). By the field taken, each kind near is answered with the number of its name,
  the table that has it, its string's length, and whether the string holds a "<" or a line's end. A foe's bar is
  answered the same way by its own number, with the kind it stands for: a second reading of the same name that shares
  nothing with the first. A bar's number is looked for in every table besides. Never the string, and no other value of
  a row. A new kind of reading, so it is in the program and verified whole; which entries are searched is data.
- With `tables = true`, EldenNet's own reader tries the two stores too (since package 52), through the build's table
  alone and with no code of the survey's: it proves each store as it does in play, a stretch at a time, then looks up
  the name of each kind near (by the kind's row, where the table places the field `name_id`) and of each foe's bar (by
  its own number). The report's `store_reads` hold how far each proof came, what refused it and at which table; and for
  a name its number, the table that has it and its string's length in UTF-16 units. The string is copied in memory, as
  in play, and let go; it is written nowhere. At most 128 names, and what is over is counted.
- The survey tells for each table of numbers a mark of its own name: 32 bits of FNV-1a over the name's letters. A
  build's table may keep the mark (`type_mark`) and hold a table to it (Engine's K351, K358). The name is written
  nowhere.
- `ranges`, in `[seek]` with `tables = true` (since package 51): one to eight entries of the text's store whose groups
  are told as entry, first id and last id: which ids a table has, and nothing of what they say. For the tables that hold
  the names of places and of people. At most 16,384 groups in the report, and what is over is counted.
- `fields`, in `[seek]` (since package 51): one to sixty-four fields of the build's table, by class and name, with an
  element for an array (`"menus.screen_state"`, `"boss_bar.name_id[0]"`). EldenNet's own reader reads each twenty times
  a second through the table, as the game will read it. The report gives each field's looks (read, nothing there,
  failed, no place in this build), its changes, and up to 512 stands: from when to when it held one value, by the job's
  own clock and step. A number is told as it is; a handle only by whom it names (no one, the main player himself, one
  who stood near, by the number of their kind, another), and a pointer only as there or not. The character's name can't
  be asked for. The fields of the character's sheet, their things and the save need the owner's word (`--allow-sheet`).
- `character.felled_by` among the `fields` asks two things: the player's own, as any field, and the same field of every
  character near, five times a second. The report's `felled_rows` then hold a row for each state of each character:
  alive or dead, whom the field names (no one, the player, one near by its kind's number, another), and from when to
  when. A character that lives again has a new row. Their handles are compared in memory and written nowhere.
- `bodies = true`, in `[seek]` (since package 61; it needs `fields`): about five times a second (round 71), characters asked for by their
  handles through the table's `[chr_sets]`, a lead or not, near or not: the holders of the great foes' bars, the talk's
  speaker, those on the set of the summoned, and whoever reads type 19 in the slots of the place of the fight, or with no
  bar of the place that the nearest stands in. The report tells a row a state (`bodies_rows`: which character, how it
  came to be asked for, found or not, near too, its two numbers, type, team, dead bit, health as none, some or all, the
  looks and times), and how the eight nearest were found by their handles beside the near list (`bodies_near`). No
  handle is written.
- `bodies_of = [543430010, 533181010]`, in `[seek]` beside `bodies` (from package 78 on): one to eight npc rows. Whoever has
  one of them, or reads the type of an invader (9), is then looked for in every list the game keeps, whether the list of
  who is near has them or not: the open field's list of bodies, a stretch of it at each look, and the four small sets.
  Once met they are asked for at every look, in rows of `bodies_rows` of their own (how: 6), and so is whoever the player
  locks on to (how: 7), by the lock alone. `bodies_sets` has the number of the set that each character's handle names, by
  the character's number in those rows. The recording's list of who is near names them too: bit 8 of a row's flags says that
  the near list left them out, bit 16 that the job looks for them; and its places for bodies near go to them first, up to a
  hundred metres away.
- `points = true`, in `[seek]` (since package 64; it needs a `[[watch]]`): for the player's body and up to four near it
  (within eight metres, alive), a walk from the body's own object through its pointers, six steps deep at most, once
  the body has stood still for half a second. Of each object only the places are kept where three numbers are a point
  within a metre sideways and 0.25 to 2.6 m over the feet: in the world, or in the body's own axes where a turn stands
  beside them. About ten times a second each is read again and written when it has moved three millimetres. All of it
  goes into a file of its own, `lodestar-points.bin` (384 MB at most; read and checked by `tools/tape/points.py`):
  steps and offsets, millimetres from the feet, the body's place, turn and animation number, its kind and entity
  number. No byte of an object stands in it as it is, so no text can; the save data's object, the character's sheet and
  other characters' objects are not entered. The report has counts alone (`body_points`). A walk of the player's body
  ends after 25 seconds at the latest, of another's after 15, with what it has by then, the nearest objects first; those
  who can speak come before beasts. Give a step's wait the time for it, and do the poses after it. (Package 64's walks
  had no such end, and none ended: round 54.)
- `points_from = 0x3B0`, in `[seek]` (from the next head on, 6574b5bf1; it needs `points`): of a body's own pointers the
  walk enters this one alone, and goes four steps deep. A walk of everything meets more points three steps deep than it
  keeps, so what it did not tell proves nothing (round 55, Kale). With a first step that is known, such a walk is short,
  and any job that takes the player to somebody of another model can carry it to find the head of that model.
- `points_of = [44909310, ...]`, in `[seek]` (from package 76 on, 54e27e31d and 63abfc773; it needs `points`): the npc
  rows of those the job is for, 32 at most, each once. Only they are walked: nobody else takes one of the 24 places a run
  has for bodies, and of the player there is the pose alone (so `points:player` is refused beside it). Without it whoever
  comes within 8 m takes a place, beasts too, and a job with a ride in it spends them on the way (round 66: the 24th was
  gone half a minute before the tester came to the person). Name every row of the person that the maps hold
  (`docs/research/eldenring/leads/named-census.json`): where they stand by now depends on the tester's character.
- `turns = true`, in `[seek]` (from package 70 on; Engine's K1214 and K1215): the numbers that turn with the view, for
  the game's own compass (O280). From the first press on the walk goes through the HUD's own object and the menus' whole,
  then behind their pointers, copies each object twice, and keeps what stood still; at two more directions of the view, 45 degrees apart or more, and back
  at the first within 10, only what was another each time and came back is left. That is followed ten times a second.
  All of it goes into `lodestar-turns.bin` (64 MB at most; read and checked by `tools/tape/turns.py`, whose `fit` says
  how each number goes with the heading). The report has counts alone (`view_turns`), and says which cap was met. It goes
  by the heading and never by a press, so a step may take its time; the view must stand still for some seconds in each
  direction. `turned:1` to `turned:5` ask for the stages: the walk and its second copy done, the second direction, the
  third, back at the first, and 300 degrees turned since. Without the lead `hud_leads.compass_heading`, or the way to the
  sheet (which it must not enter), the search isn't made, and the log says so.
- `[seek.marker]` with `from` and `at` (from package 73 on; the owner's floating choices, Engine's K1321): which line of a
  person's list or question is lit. `from` is the press at which the lit line first stands still, `at` the lines (1 to 16) it
  stands on at that press and the three after it, as `[1, 2, 3, 1]`: another line each time, and back to one of them. The
  walk goes behind the menus' object alone; each of the four presses is followed by a wait with the hands off (30 seconds
  for the first walk, 10 for a copy: round 65's walk and its second copy were done 4.7 s after the press, each later
  copy within 1.5 s). Kept is what goes by one a line, or by one step a line, or is one thing on one line and
  another on the rest, and a pointer that goes by one step a line. It is followed by its way from the menus at every look,
  so past both ends, into a shop and through a list opened anew; and the objects on the way tell their small numbers that
  change (whether the window is seen); as each is first seen, and as it comes back, it tells its small numbers that stand
  still too, and how many bytes lie between where two pointers side by side lead: a list's number of entries is one or the
  other (Engine's K1348). It writes `lodestar-turns.bin` as `turns` does, its schema 2; `turns.py marker` lists
  the numbers, the likeliest first, and with an object's number what stirred in it. Never told: a whole number above 31, what
  reads as letters in either kind of text, and where a pointer stands (only how far it moved, or how far the next is from it). `marker:1` to `marker:4` ask
  for the passes, `marker:5` for a marker that has moved since. A press before its line's pass is done ends the search, and the
  report says so (`turn_missed`). THE MOUSE moves the lit line, so such a job says to leave it alone.
- `[[seek.marker]]`, two to four times (from package 78 on; a shop's page, Engine's K1433): one such search after another in
  one run, each with four presses of its own, which come after those of the one before (a shop's lit good, then the number
  of pieces in the box). A search begins at its `from`, anew behind the menus' object, and that ends the one before: it
  follows nothing any more, and the log tells its counts (`stage=marker_ended`); the report has those of the last, and
  `turn_missed` for any of them. Each has its own file with a cap of its own: `lodestar-turns.bin`, `lodestar-turns-2.bin`
  and so on, and `turns.py` reads each by itself. The stages are counted on: `marker:6` to `marker:10` are the second's.
  What must be seen to go as its page closes is therefore asked before the next search begins. Not beside `turns`.
- `[seek.marker]` beside `turns` (from package 77 on; the compass): a switch afterwards. Once the view's search has come to
  its fifth stage, the same objects are gone through again, led by four presses with something shown, away, shown and away,
  so `at` must be `[1, 2, 1, 2]`. Kept is what is one thing whenever it is shown and another whenever it is away: one bit of
  a byte, a whole number below 32, a share, a pointer that is there or not. Where there is more than the room holds, what
  stands in the objects that the first search told of is kept first. The file is schema 4 of `lodestar-turns.bin`, and
  `turns.py switch` lists it; `marker:1` to `marker:5` ask for its stages, 6 to 10 of the report's `turn_stage`. Not beside
  a `place`.
- `place = [x, y]`, in `[seek]` beside `turns` (from package 75 on): what holds a place in the picture, by its two numbers,
  in pixels of 1,920 by 1,080 counted from the picture's middle. From package 77 on it is also looked for from the upper left
  corner and from the middle of the upper edge, in pixels and twentieths, and as pixels at twice the size; and every object
  met is looked into, a million at most. All at once: `turned:5` asks whether it is over.
- `uses = [0x1068, 0x1070, 0x1074]`, in `[seek]` (from package 77 on), 2 to 8 places in one object, each 0x80 or more: which
  of the game's functions use them. Three kinds, 256 of each at most: `together`, those that reach two of the places at
  least from registers; `sets`, those that write one of them and reach no other; and `part`, those that only take the
  address of something up to 0x40 bytes before them, as for a part of the object that is set by its own. Read once, while
  the save loads. The log alone tells it: `stage=uses` (how many of each), `stage=user` (where one begins, how long it is,
  how often it is called), `stage=use` (the places it reaches from the same registers, whether it reads, writes, changes or
  takes the address, and of how many bytes) and `stage=caller`. Places and lengths; no instruction and no byte of one.
- `part = [0x1038, 0x38]`, in `[seek]` beside `uses` (from package 78 on): who sets one byte, the second number, of the part
  that stands at the first number in an object, where the code only passes the part's address on. The address is followed
  through registers, through calls by their own address up to four deep, and into the functions of the part's own table.
  The log: `stage=part` (how many take the address, hand it on, and how many calls go by a pointer and so can't be
  followed) and `stage=setter`, 64 at most, each with its place, its length and by which way it was reached. And `whole=`
  on `stage=user` and `stage=setter` is where the function begins that the piece belongs to.
- `talk_words = true`, in `[seek]` (since package 65): from the first press on, EldenNet's own reader proves the sheet of
  the talk's lines and the tables of their texts by the layout's `[talk_words]`, and looks up each line spoken once. The
  report has counts alone (`talk_words`): the state and the test that failed, if one did; how many lines were heard; and
  how many had their words, no text's number, a number that no table has, or could not be read. No word and no number.
- `flags`, in `[seek]` (since package 57): event flags of the job's own, by ranges, as `[[3745, 3759], [9290, 9290]]`;
  512 at most (46 until package 61), all ranges together. They are asked with the round's own 209, once a second. The
  report's list of flags has them after those, of the kind `job`: answered or not, set at the first answer, set now,
  and each change with its time. A change is a moment for a picture, as any watched flag's.
- `sheets`, in `[seek]` with `tables = true` (since package 53): one to eight of the game's param tables, by their
  numbers in its list, searched row by row at the end of each walk. The report's `sheets_search` says of each: which
  fields (by four bytes) hold ids of which text tables, and which hold numbers of event flags, with how many rows; at
  each press the player's map and place there, and the rows within three hundred metres along each axis, the nearest
  first, with their distance and the fields that told it (in the open country also the rows of the squares beside the
  player's own, each 256 metres wide); the text's table and length and the flag's state of the four nearest; and each
  spoken line's row, or the nearest row below. Places, counts, row ids and lengths: no other value of a field, and no
  text.
  A field is told as one of texts when at least half of its numbers above nothing are ids of some text table, the 24 with
  the most different ones; and as one of flags when it holds eight different flags or more and is not mostly other
  numbers. A plain number (a price) and anything of one or two bytes are not told. It needs no step of its own: the walk
  runs at the title and again after the first press, there a second or two in round 41, so it can ride in any job
  (package 73's list job does).
- `[seek.items]`, with `tables = true` (since package 56): the names of the game's items by their numbers. `goods`,
  `weapons`, `armour`, `talismans` and `ashes` each name up to three entries of the text's store, in the order they are
  searched; `list = { at, off, step, len }` says where a list of goods is: in the sheet itself (`at` left out or 0), or
  behind the pointer that stands `at` bytes into it (since package 57), with 3,072 entries at most (512 before). At each
  press, and as it goes on, the round reads the gear by the places of the build's table (`[gear]`) and that list, and has every number looked up twice: by EldenNet's reader, in the tables that the build's table names, and by the
  walker, in those that the file names. The report's `store_gear` has a press, the place, the kind of item, whether it is
  the slot in use, and the number; `store_goods` a press, the entry, the kind, the number and the count: every kind of
  goods at the first look, then at each press only the entries that have changed since (three zeros: gone; until package
  57 the whole list at each press). What is no goods is only counted: `store_goods_entries` has the entries in use, the
  goods among them and the last entry in use. `store_names`
  (type 3) and `item_lookups` the table and the length of each number's text. Never a text. It reads the sheet, so its
  start file carries `--allow-sheet`. EldenNet itself does not read the list of goods in play (Engine's K535).
- `near_parts` (since package 53): one part, by its place (`part` is needed), of each of the four characters nearest to
  the player, with what stands a step behind it where `behind = true`; read at every look, like one part of the player.
- `near` and `near_parts` without `part` (since package 57): the four characters nearest to the player themselves, up to
  0x2000 bytes of each with 64 objects behind it, and every part of each, with 32 objects behind each part, in turn; the
  watched objects at every look. A watch of all parts leaves out one that is named alone. All of a job's watches together
  may ask for 768 KiB a look (256 before).
- A job that watches those near has **the summoned** among them, before all others: the game's own list of those near
  never holds a called spirit (rounds 30 to 32), so the round takes them from the list of the summoned, with their
  distance from the two places. A slot of the four is theirs whatever the distance, and the tape marks them (bit 4).
- Every round's report has the **blows** (since package 57): each time someone near had less health than a look before, a
  second ago at most: when, the two numbers of the one struck, and the health before and after. Who struck is not in it:
  that is what package 57's round looks for.
- A step that loads a save asks for `looks` and nothing else. Round 40 showed why: the field that package 52's step
  waited for does not change there, and a step that was done was told "not gathered".
- `field:N` in `expect`: the job's N-th field changed in this step's span. `looks` asks for looks at the fields too,
  where the job has some.
- `behind = true` on a watch of `player` or `parts` (since package 51): what stands a step further, behind each word
  that leads to an object, in turn (512 objects behind the player's, 128 behind each part), with the watched object
  itself at every look. `part = N` on `parts`: that part alone, with 64 objects behind it at every look; a watch of all
  parts leaves out one that is named alone.
- A picture is taken only where the build's table names both pages of the main menu that show the character's name, the
  system page and the status page, and neither is up (since package 51).
- `from` must be 0 for `talk_record`, `save_data`, `sheet`, `player`, `parts`, `near_parts` and `near`: they are reached by a
  pointer and read from their beginning.
- A wait with no `detail` has the program's own words for standing still.
- The character's name is cut out of every copy by its field's place, before the scrub looks for its letters; both are
  counted in the report (`name_cuts`, `name_hits`). How many letters stand in that place is told as `name_letters`
  (since package 53), for the tester to say in chat whether it is so; never a letter.

## 4. What a job file can never ask for

- An address, an offset into code, a pattern, a class name or a process. Objects are labels; `from` and `span` count
  inside a labelled object.
- A write, a call, a hook, a key press, a network use, another program. There is no operation for any of these. (One
  package is excepted, for the three changes that the owner allowed on 2026-12-25: section 10.)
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

The start file passes the file's SHA-256, `JOBS.json` carries the same, and the launcher compares. The run's folder
holds the job's file itself (`job.toml`) beside the data, and `job-runs.json` names its hash and that of every file of
each run, so that the data can always be laid beside the exact job it came from. The DLL holds its copy to a sum the
launcher gives it, and its log has the first eight digits of the hash (its own rule takes longer ones out).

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

## 6a. A step says exactly where to go and to whom (the owner's word, 2026-12-24)

After package 58 the owner said that its steps were cryptic ("the small tree", "the merchant at the ruined church") and
that they had a hard time finding out who and where was meant. The veiled wording was mine: the names stood in the chat
alone, away from the panel. From now on every step that sends the player somewhere says, in the panel itself:

- **who or what**, by the name the player knows it by, and what they look like if there are several;
- **the area**, and **the nearest grace** by its name;
- **the route** from that grace, with a direction and a landmark, if it is not in sight of it;
- **what to do if they are not there**, or if that character has passed this point of the story.

The names are the ones a player's guide uses, looked up on the wiki and against our own notes before the package is
built. They are typed by us, never read from the game's files. ASCII still holds (Kale, not the accent). A step that
goes nowhere needs none of it.

**No step lasts longer than two minutes** (the owner's word, 2026-12-24), a wait or a thing to do. What needs longer is
split, or left out. The package's builder refuses a job with a longer wait; a step to do is ours to judge as it is written.

The dry run is read once more with one question: could someone who has never seen our
notes walk there from this text alone?

**A step names a box, a button or a page by the words that stand on it** (2026-12-27). At "Type kale in the search" the
owner asked "which search?": the menu has more than one. Write the page, then the words on the box, then what to type.

## 6b. The panel, its keys, and a list of steps without a reading (O265, 2026-12-25)

The owner asked for a panel in the game that says what to do, with checks and a screenshot. It is the rounds' own panel,
made to serve any package.

**What the panel shows.** One step at a time: the step under way with its words, the others by their title alone. A done
step says how it ended.

| Key | Button | What it does |
|---|---|---|
| Pause | the step's own words | the step went as expected |
| F10 | Went wrong | the step ends, and the note box opens about it (probe builds) |
| F8 | Skip | the step ends; its mark is stamped all the same, since the round counts marks; nothing is asked about it |
| F9 | Picture | a picture now (probe builds); the step goes on |
| Scroll Lock | the panel's last line | a note; the step goes on (probe builds) |

A key that another program holds is left out of the button's text; the button still works.

**The answers** go to `answers.jsonl`, a line as each step ends, so that a crash loses none: the run's own line, a line a
step (`answer`: expected, wrong, skipped, or none for a wait), and the run's end. A job keeps the file in its folder.

**A list without a reading** is a file of its own form, read by the same reader (`read_steps`): `--steps FILE` beside a
start as a player's, `--check-steps FILE` to read it and start nothing.

A probe build's launcher also takes a `steps.toml` that lies beside it, without an option, so that a play package starts
with a double click. If that file cannot be read, the game starts all the same and the panel says so. A minute after the
last step the panel closes by itself; the keys for a note and a picture stay.

```toml
schema = 1
id = "play-9"
what = "talk that does not repeat itself"

[[step]]
title = "Ask the smith twice"                  # at most 56 characters
where = "the way there, from which grace"      # at most 240
do = "What to do."                             # at most 400
should = "What should happen."                 # at most 240
minutes = 2                                    # 1 to 60; said, not measured
button = "I asked twice"                       # at most 32; left out: "As expected"

[[step]]
title = "Stand still"
wait = 20                                      # ends by itself; no button and no minutes
```

Section 6a holds for these texts too. Each start gets a folder, `%APPDATA%\EldenNet\steps\<id>-<n>`: its answers, and in
a probe build its notes and pictures. If steps are left when the game ends, the next start goes on at the first of them,
as long as the file is unchanged; `--steps-anew` begins at the first step.

**Pictures beside a list** go by EldenNet's own looks (`set_look` on the watch block). None is taken at the title, during a
load, on the status page or the system page, or where no look came or the last is older than two seconds. The test
picture is deleted at once, because that folder goes out with the tester's logs.

**From package 70 on the list is drawn in the game's own picture** (the owner's word, 2026-12-27; Engine's K1208 and
K1209). GraceUI draws it, the one in the game's folder: a package carries none. If it is whole and new enough, the list
is in the picture; else the panel's own window shows it as before, and the console says which and why. In a read round
EldenNet connects to GraceUI for this alone: no key, no chord, no notice, no page. The keys in the table above stay the
launcher's, and so does the note box, whose words the list shows while they are typed. The list leaves the picture for a
press, a note and F9, and for every picture while the note box is open. F7 moves the list to the other side of the
screen: no job may ask for F7. The sheet says in one bullet that GraceUI hooks the game's drawing and controls for it.

**F7 at a job's end packs its files** (the owner, 2026-12-27; O281; f8962781a, from package 70 on). At the last row, when
nothing is left to do but to close the game, F7 no longer moves the list: it asks for the packing, in both forms of the
list. Once the game has closed, the launcher writes one `EldenNet-<job id>-<date>.7z` into the folder that Windows names
as Downloads (the logs' folder where it names none) and shows it; a second one of a day gets `-2`. Who forgot the key is
asked once more on the console. Nothing is sent anywhere. **Only what the job itself wrote goes in**: `is_job_file`
(job_run.hpp) names those files, so a new kind of output file is added there, or it stays out. The console counts what
was left out. The last row's words are the launcher's own (tasks.cpp, `kJobEndTitle`, `kJobEnd`) and speak of F7. **An
`[end]` in the job file takes their place, so it has to speak of F7 itself**, or is left out, which is simplest. A
trials' package has the same launcher from the next one on, and its sheet needs the words then.

## 6c. Before a package is built again, its worth is weighed against its time (the owner's word, 2026-12-26)

In the owner's words: "next time justify redoing packs against time they take (if it's a minor thing or something we
can bypass/get around let's not wait half a day for it)."

So before a round is done again, even when the owner asks for it, they are told these four things first, in a few lines:

1. What is missing, and who waits for it.
2. The way around it, if there is one: a reading already held, a value good enough for now, or a step in a package that
   goes out anyway.
3. What it costs: the hours of the check, and the minutes of play.
4. The recommendation: do it again, get around it, or let it ride with the next package.

A small thing is not a reason for a package of its own. It goes on the list for the next package, whose check has to run
in any case. A job file alone, with the programs unchanged, needs a dry run only (section 8), so that way is looked at
first.

## 7. How the reader itself is proved, once, by a full verification

- The four jobs of package 50 written as files must give the same steps, marks, folders apart, and roots as the
  compiled ones, compared field by field in a test. Only then are the compiled ones removed.
- Each rule of section 5 has a file that breaks it, and each is refused by the launcher and by the DLL.
- A run of cut and changed files (every length, every byte changed) never crashes the reader and never passes with
  more than the limits, under ASan and UBSan.

What has passed (2026-12-22, on the fake game, clang-cl Release; commit 255bfe19 of `feat/lodestar` holds both the
files and the compiled jobs):

- Job 2, 3 and 4 from their files read the very roots the compiled ones read (75, 107 and 71; none missing, none more);
  job 1, which has no tape, walked the same tables. Steps and marks are equal word for word by a unit test. Every other
  check of the compiled jobs' cases passed on the files too.
- A second run of a file goes into `again-1` and leaves the first run's files byte for byte; a changed file under the
  same id is refused with nothing written; a file that is not the one named, that lacks the word or that breaks a rule
  starts nothing; a copy changed between the launcher and the DLL is not read.
- Each kind of `expect` answered yes and no.
- Still to pass: the ASan and UBSan run, with the full verification of the head that holds this.

A step says what to do and where in its own words, or the message with the package names the place (a file names none of
the game's). It never points at an earlier round: package 54's "where package 53's second job began" told the tester
nothing.

## 8. What still needs a full verification

A new kind of reading, a new label or a new `expect`; a higher limit; any change to the DLL, the launcher or the tool.

A change to `gal/` alone does not, where all of this holds (Engine's K345): the diff only adds, with no line moved,
retyped or removed; an added field lies inside an extent the verified program already reads for that class; an added
table of names is one the survey walked, with the reader's bounds and counts agreeing with the walker's; `lint --gal`
and a dry run of each job pass; and `JOBS.json` carries `gal/`'s hash beside the jobs'. Anything that moves or retypes a
field, changes a size or a stride, or adds a class, is a new verification.

## 9. Engine's rulings on the three questions (K315)

1. The reader lies in en-gal, beside the layout's reader. en-proto keeps the plan number (one new plan, "a job file"),
   and the DLL gets the file's path the way it gets `gal/` now.
2. `expect` is in the first version, with the four above.
3. `sheet` and `save_data` hold the owner's numbers (level, runes, what they carry). A file naming either is refused
   unless its start file also carries `--allow-sheet`, which Lodestar writes only after the owner's word for that
   package.

## 10. The words of the trials (O268, 2026-12-25): one package, three changes

The owner allowed three changes of a moment, and nothing beside them (docs/ops/spikes/2026-12-25-first-writes.md,
section 6). A step names which of them it is by one word. No word says where anything lies, or what is put there: the
program knows its five places, and a file can't name another.

| In a step | What it means | Where it may stand |
|---|---|---|
| `trial = "look"` | the one the game offers a talk with is asked to look at the player | a wait of at most 10 s |
| `trial = "row"` | the text's number of the list's last line is at none until the press | a step of the tester's, together with `save = "changed"` |
| `trial = "learn"` | which lines are spoken is noted, in memory alone; nothing is changed; a second one learns anew | a step of the tester's |
| `trial = "text"`, `"voice"`, `"both"` | those lines are spoken without their text, their voice, or either | a step of the tester's, after one that learns |
| `trial = "hush"`, `"hush_far"`, `"hush_both"` | the voice's number of those lines leads to one that no sound has, near their own, far from any, or the near one and no text (package 67) | a step of the tester's, after one that learns |
| `save = "first"`, `"again"`, `"changed"`, `"back"` | the game's save written in this step is kept (`first`) or compared with that one | a step of the tester's |
| `trial = "turn"`, `"turn_all"` | the body of the one the game offers a talk with is turned to the player and followed as they walk, by the first place of its heading or by all four; softly back at the end (package 74; first-writes section 9) | a wait of at most 30 s |

A trial comes only after the first press. What the launcher says of a save is "the same", "not the same" or "not told",
in the step's answer and in its log. Where `again` was not "the same", `changed` and `back` are "not told" (K952). In every
step with a word of the talk the report counts how long each line stood (`trial_lines`), by 1, 2, 3 and no number of it.

From package 67 on, all the lines learned are changed before the talk begins, eight at most at one time (round 58: with
two at a time the third was not reached, because a line without a voice is over at once). While a step asks for a save,
a line under the panel's buttons says whether the game has written it, so the step's text tells the tester to wait for
that line. The launcher's log says in counts why a word on a save is what it is (`save_facts`, `save_blocks`). Rests that
are to bring a save lie two minutes apart, the first one two minutes after the loading (round 59: the game seems to leave
out a save within about a minute of the last).

Such a file is refused by every program unless four things hold:

1. its start file carries `--allow-write`, which stands only in the package of the trials;
2. the DLL is that package's own, built with `EN_TRIAL`. Any other eldennet.dll refuses the job, and does not know the
   name of the file that writes;
3. `eldennet-trial.dll` lies beside it. Without it the round reads on and tries nothing;
4. the package was built as the kind `trial` (tools/spikepkg/build.py). Every other kind refuses the job, the file and any
   program that knows it.

The dry run of such a job asks the fake game itself what it saw: who looked at the player and for how long, which lines
came without text or voice, and whether everything stood at the end as it stood at first.
