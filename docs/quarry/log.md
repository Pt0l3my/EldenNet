# Quarry's draft log entries

Drafts for [docs/REASONING.md](../REASONING.md), written on `docs/quarry` by the devkit's session. The Engine session
numbers and places them when it merges; an entry keeps its draft id here.

### y1.1 A trial of one number as an RSA key takes about 24 µs, so trying every number in the executable is affordable

`2026-12-22` · FACT (the time), LIKELY (the total) · `#devkit` · refs: O74, O102, proposal 0013 §5

- Measured in the cloud container on 20,000 random 2048-bit numbers, with OpenSSL's arithmetic and the usual exponent:
  24.0 µs each. 107 passed the first block's test by chance (one in 187), as they should: a number between half and
  all of 2^2048 passes about once in 185 on average.
- An 80 MB file has about 40 million numbers that are odd and have their top bit set, over both byte orders: about 16
  minutes of one core, before empty stretches are skipped. The owner's PC and our own arithmetic will differ.
- Two changes make it cheaper and wider, measured the same way. The exponents 3, 5, 17, 257 and 65537 share one chain
  of squarings: all five take 30.0 µs, against 22.8 µs for one (537 of 20,000 then pass the first block by chance).
  And a real key's number has no small factor: dropping what divides by a prime below 1,000 leaves 16% (319 of 2,000),
  below 65,536 leaves 10% (194 of 2,000). With the first, about 6.5 million trials, three to four minutes of one core.

### y1.2 The DCX and BND4 layouts are confirmed by DataPiler's jobs; the archives' layouts are leads

`2026-12-22` · FACT · `#devkit` `#datapiler` · refs: WHY§72, WHY§73, WHY§80, DP28, O48

- DataPiler's own reader (0.2.31 on) opened DCX files and their BND4 binders on the owner's PC: the map masks (KRAK,
  with the game's Oodle), the 72 map-information binders and the ground models. The devkit writes its own from those
  facts. Nobody of ours has yet read an archive's index, its path hash or its encrypted ranges.

### y1.3 The quick search for keys finds the ordinary ones in a real program, in a third of a second

`2026-12-22` · FACT · `#devkit` · refs: proposal 0013 §5

- Over a 197 MB browser binary in the container, `en_devkit`'s searches took 0.3 s and found 205 RSA public keys in
  their binary form (195 different ones), as a program that carries certificates should have. So "none found" in the
  game's executable would say something about the game, not about a search that finds nothing anywhere.
- Our own arithmetic takes about 65 µs for the five exponents, against 30 µs with OpenSSL's: twice as slow, and fast
  enough. It agreed with OpenSSL on 15,000 results and with Python on 1,240.

### y1.4 The key check on a file of the game's size takes seconds, not minutes

`2026-12-22` · FACT · `#devkit` · refs: proposal 0013 §5

- The clang-cl build under Wine, on an executable of 85 MB cut from a real program, with three archives of our own whose
  keys lay plainly near its end: the quick searches took 0.2 s, and the trial, on three threads of a busy machine, tried
  every place in 9 s and found all three.
- With no such key in the file, the trial went over it once for each archive, 26 s in all, and said "none" for each.
- About one place in 460 passed the filters, so the time follows how random the file is: the 13 minutes of one core for
  a file of random bytes stay the worst case.

### y1.5 What the clang-cl suite needs before it can be all green in one tree

`2026-12-22` · METHOD, FACT (what was measured) · `#tests` `#devkit` · refs: BUILD.md, O221, K264, K318

- A plain `ctest` in a cross build lists the 11 unit-test programs and fails each in 0.00 s: it hands them to the Linux
  shell. They have to be run under Wine by hand (BUILD.md says so); three at a time, all 11 took a minute and a half.
- `launcher-eldennet-read-foes` needs `EN_PROBE=ON`: only that launcher can take the pictures it checks. With the option
  off it is listed all the same and fails on every rule about pictures. Switching the option on in a tree that is
  already built compiles 9 files, and off again 8, so one tree serves both.
- Two of the reading cases hold a count that chance can move by one. `read-body` wants `spare_waits` of 1 or more (the
  harness says it is bound to timing) and once had 0; it passed when run alone. `read-foes` wants exactly 3 starts told
  for two bars and three episodes, and once had 4: one look fell between the fake game's two writes, and the report has
  the two starts 206 ms apart, one look of five a second.
- The long cases mostly wait: one after another they left the machine's load near 1 on four cores, and took 82 minutes
  before the time limit stopped the run with eight to go. Two at a time, each with a copy of the Wine prefix (690 MB),
  those eight took 10 minutes instead of 15, with no failure but `read-foes` on its pictures.
- **Later (2026-12-22):** three at a time, on the merge with 29741a5b, clang-cl's cases took 32 minutes, `read-foes`
  apart. Two cases failed there and passed alone: every `probe-exe` case writes the same `derive-<toolchain>.json`, so
  two at once overwrite each other; and `launcher-e08` (MinGW) logged exit 18 while the harness was given 0 (LIKELY
  lost by `xvfb-run`). CTest's own lock keeps the cases apart.

### y1.6 The game's archive keys lie in its executable as plain text, and our own search finds them all

`2026-12-22` · FACT (the owner's run, 2.7.2.0, package 0.1.0-devkit.1) · `#devkit` · refs: O74, O102, ER08 §4.1,
proposal 0013 §5 and §9.1, S7.11.c

- **The key check passed whole.** All seven archives opened with the game closed, each index whole and each statement of
  the lead true. The first search found every key, in the usual text form (ten label ends for five keys, two each); the trial was not needed.
  Searching and opening took 10 seconds in all, on one thread.
- **Five keys open the seven archives**, so some share one. That is no chance hit: a key counts only when it opens every
  block, and the smallest index has 1,477 of them. The file's five other keys, in the binary form, open none.
- **The index's layout is a fact now** (ER08 §4.1's lead): the header, the buckets, entries of 40 bytes, a hash in the
  bucket it belongs to and no hash twice, the digest's and the file key's places and ranges. 130,873 entries in all.
  They fill each `.bdt` to the last byte, with no gap and no overlap.
- **What an entry leaves out:** a file's own size is given for 27,567 entries only, a fifth of them; the reader has to
  take it from the file's own header in the rest. 80,193 entries (61%) name a digest, and the same number a key; one
  archive's 33,755 have neither, so its files are LIKELY stored in the clear.
- **Not shown yet:** the path hash, what the digest covers, and the files' own encryption. The match shows those.

### y1.7 Two changes the key check asks of the reader

`2026-12-22` · FACT (the numbers), proposed (the change) · `#devkit` · refs: y1.6, proposal 0013 §5

- **The trial would have missed these keys.** Their exponent is none of the five it tries. So if an update ever moves
  the keys out of the text form, the trial as it stands says "none" and proves little. The time per block (0.14 ms at
  most) says that the exponent is still a short one.
- **Opening an index whole costs more than a look-up needs.** The largest index has 28,223 blocks, up to four seconds of
  one thread on the owner's PC, and a path that no archive holds would open all seven. Each block opens by itself, so a
  look-up needs only the header's, the bucket's and the entry's: half a dozen blocks, about a millisecond. Each block
  still proves its key by its leading zero. The commands go on opening each index whole.

### y1.8 The reader is whole on invented files, and the match is built to settle what they can't

`2026-12-22` · FACT (the tests), METHOD · `#devkit` · refs: O74, O102, K348, y1.6, y1.7, proposal 0013 §3, §5 and §9.2,
S7.11.c

- **Built:** the look-up that opens only the blocks it needs, the files' decryption, the packed files through the
  player's own Oodle library, and the inner archives. Everything is our own code, checked against the published vectors
  of FIPS 197, SP 800-38A and FIPS 180-4, and against small archives that the tests make.
- **What the tests can't show** is that the game's files are laid out so. The path's hash, the files' decryption, what
  a digest covers and where an unsized file's end lies are still leads. `devkit check` settles each on the owner's PC,
  by a copy that another program (Smithbox) unpacked there.
- **The digest is tried in six ways at once:** over the stored or the decrypted bytes, without the index's salt, before
  it or after it. All six run on the first 64 files that have one; after that only those that held for half.
- **A file without a size of its own keeps its filling.** The stored length is a multiple of 16. If the packed file's
  header doesn't give the length either, the reader says that the size is from nowhere, and the match counts how many
  such files there are and how their copies differ.
- **A name in Windows' list of running programs is all that is asked about the game** for the part that runs beside it.

### y1.9 DataPiler can ask whether a name holds given words, and no answer can carry the name

`2026-12-22` · DECIDED (DP38), FACT (the tests) · `#datapiler` · refs: DP38, S100 (DataPiler, 0.2.43), K340, WHY§1478

- The step `check_names` answers yes, no or no text for a number and one to three words of the job's own. The table it
  makes has four columns of whole numbers and none for a name or a word, so no later step can write one.
- **An answer names its question by its place in the list**, so the words aren't repeated in the share file. The share
  file's own record of the job's sha256 says which list it was.
- A word may itself be a name of the game's, so a job that breaks a bound is refused by the place in its file, and the
  word is never quoted, on the page or in the log.
- The job is en-0046 (`docs/research/eldenring/jobs/en-0046-name-check.json`): the 104 questions of Lore's list, 78
  profiles by 102 numbers. DataPiler 0.2.43's own check of a job file takes it whole. Its answers aren't in yet.
- The owner decided it as DP37 on a branch cut from DataPiler's `main`. DP37, S99 and version 0.2.42 were already taken
  by WHY§719's key tables, so it stands as **DP38**, S100 and 0.2.43; WHY§1478 and the roadmap's S7.11 name it DP37.

### y1.10 DataPiler's newest version isn't on its `main`

`2026-12-22` · FACT, METHOD · `#datapiler` · refs: WHY§719, WHY§720, DP37, DP38 (DataPiler)

- `main` and the last release tag are 0.2.41. The version the owner ran on 2026-11-28 is 0.2.42, on `feat/v0.2.42`
  alone, never merged and never released. A branch cut from `main` misses the key tables and the `key_layout` label,
  and takes numbers already in use; an update built from it would have taken the key tables away from the owner's copy.
- 0.2.43 is built on `feat/v0.2.42`. Until that line is on `main`, the newest `feat/v0.2.*` branch is the one to start
  from, and the numbers in DataPiler's DECISIONS.md and settled.md are read there.

### y1.11 Lore's three unexplained name numbers: one, two and two rows, and none is a bar's number

`2026-12-22` · FACT (from the lead files), open for (b) · `#devkit` `#roster` · refs: K321 item 4, roster.md §8, WHY§47, WHY§32, O59

- (a) In `roster-rows.json`, 134310 is carried by 1 row of NpcParam, 138200 by 2 and 138300 by 2. None of the
  three equals a number in the bars' band: neither one of the 269 numbers that no row uses, nor one of the 226 bar
  candidates, both in `boss-leads.json`. No run on the owner's PC was needed.
- (b) Whether a script sets down 121800, 133500, 135600, 136100, 137000 or 137100 can't be answered from these files.
  The six are carried by 13 rows, whose ids are what an event script would hold. It waits until the match shows that
  the reader opens the event scripts correctly; then it is a count, asked with a later run.

### y1.12 The reader is tested whole on the newest engine, and what a full run by hand must know

`2026-12-22` · METHOD, FACT · `#tests` `#devkit` · refs: WHY§1480, QY19, K361, S7.11.c

- `feat/quarry` 70a4c9da (feat/engine 3fd172a2 and the reader): GCC 65 of 65, clang-cl 177 of 177, MinGW 89 of 89, the
  devkit's four fuzz targets clean. The 12 `gal-*` cases that read the stores pass with the harness's count of params
  at "2", a local change that Engine's next batch carries: since e069d58d a row the table lacks is an answer too.
- Six cases need `EN_PROBE=ON`, not `launcher-eldennet-read-foes` alone: `read-foes-held` and `read-job1` to `read-job4`
  as well. With the option off they fail on the pictures or their missing folder.
- `read-foes` can also fail from the lanes: beside two other cases its run lasted long enough for a third steady picture,
  one each half minute, where the rule allows two. Alone it passed twice.
- A case started by hand in a lane needs the lane's folder in its `--prefix` argument. The harness takes that one and
  not `WINEPREFIX`, so without it the cases share one Wine prefix and stop each other in their first second.

### y1.13 The guard refused the names job's share file over our own table name; the answers were 92 yes and 12 no

`2026-12-22` · FACT (the run's log, the rehearsal) · `#datapiler` `#roster` · refs: DP38, en-0046, en-0047, DataPiler S25, S49

- en-0046 read 7,045 rows on the owner's PC and answered its 104 questions: 92 yes, 12 no, none about a number without a
  text. Which 12 is not known yet: the guard wrote no file. Its third check found that the table's name, `answers`, is
  part of one of the game's names, or holds one. It compares with the names DataPiler reads, not with every text.
- The guard is right and stays as it is. en-0047 is the same job with a table name that can be in no name, `t_dp38`, and
  a share file of its own, as a job's id and its share file are each used once. Rehearsed on invented names of which one
  held the old word: en-0046 was refused at the same place, and en-0047 passed all six checks.
- The jobs from en-0016 on call their tables `t_…` or `ct_…`, and none was refused. The rehearsal before the release used
  `answers` and an invented set in which no name held it, so it could not show this.
- For DataPiler's next version: compare a job's own names with the names on the PC when the job is added, before a minute
  of reading.

### y1.14 The names check's answers: 92 of the 102 name numbers hold the name we expect, and ten don't

`2026-12-22` · FACT (the owner's own text, by DataPiler) · `#datapiler` `#roster` · refs: O59, DP38, WHY§1478, en-0047, y1.13

- en-0047 ran on game 2.7.2.0 with the expansion and passed the guard. The answers are in
  `docs/research/eldenring/leads/name-check.json`: 92 yes and 12 no to 104 questions, and no number without a name.
- Two of the twelve are numbers the list asks about twice, and the other question is answered yes: 110610 holds `renna`
  and not `ranni`, 131310 holds `zorayas` and not `rya`.
- **Ten numbers hold none of the words the list expects.** For two of them another number of the same words is a yes:
  132000 (`roderika`; 132001 and 132002 are a yes) and 138700 (`polyanna`; 139001 is a yes). For eight there is no other:
  110400 (`twin`, `maiden`), 133100 (`boggart`), 137200 (`magnus`), 138800 (`mary`), 138900 (`maureen`), 139000 (`amy`),
  139100 (`marais`) and 147000 (`lionel`).
- A no says that the game shows another name for that number. It doesn't say which, or whether the number or our word is
  wrong: a person can carry another name before a point in their story. A second job can ask with other words.
- Numbers 138700 to 139100 are five in a row that all miss, with 139001 a yes among them, so a shift in that run of the
  list is worth looking at first (LIKELY).

### y1.15 The match passed whole: the devkit reads every file of the game as Smithbox unpacked it

`2026-12-22` · FACT (the owner's files, game 2.7.2.0; `devkit-check.json`) · `#devkit` · refs: O48, O73, O74, 0013 §9.2, y1.6, WHY§72

- **Paths.** All 130,400 files of the unpacked folder are found by their paths: small letters, `/` between the parts and
  one in front, h = 133 h + letter over 64 bits. Five stand in two archives. The archives list 130,873 files (y1.6), so 468
  of those are of a path that Smithbox doesn't know.
- **Bytes.** 130,397 files compared, 64 GB as stored, all the same; 79,727 of them are partly encrypted. Three were left
  out for their size. 73,520 are the same up to the file's own size, with up to 15 bytes of filling after it.
- **While the game runs,** 19,201 reads and none refused or different: the game leaves its archives open to other readers.
- **Sizes.** The index gives the file's own size for 27,099 files. The other 103,301 give it in their packed header, and
  none gives it nowhere. 103,281 are packed with Kraken and 20 with deflate; Zstandard isn't met.
- **Oodle.** The player's own library opened every packed file that was tried, 103,279, to the size its header gives.
- **Binders.** 74,390 of the files hold a binder, all opened, with 613,617 files in them.
- **The digest** is SHA-256 over the stored bytes of the entry's ranges and then the index's salt: it held for all 91,521
  tried, and none of the five other ways held once. So the reader can prove a read by itself, without a copy to compare.
- **Time.** Opening the install takes 97 ms and a look-up about 1.7 ms of one thread. The whole comparison read 64 GB and
  unpacked it to 105 GB in under two minutes with eight threads.
- What 0013 §3 to §8 called leads are facts now for this version of the game. The layouts of §12 wait for their own run.

### y1.16 The devkit's first version is built: the map's files and the text, and a log that can hold no name

`2026-12-22` · FACT (the code and its tests), LEAD (the layouts) · `#devkit` `#tests` · refs: O48, O228, 0013 §12, K372, K376, WHY§62 to §94

- `feat/quarry` 45738a84 has readers for map models, placement files, texture packs and images, the tiles' masks, text
  tables and the binder in two files, with `devkit map` and `devkit text`. All layouts are leads until the run.
- Tested on invented files only: GCC 65 of 65 test programs, the devkit's 82 cases on clang-cl and MinGW, 40 under the
  sanitizers, nine fuzz targets of about a minute each, and the package's own check.cmd under Wine.
- **A fuzzer's find.** The survey of an index (the key check's) called one good whose salt runs one byte past its end;
  the reader refuses the same index. The survey now checks the salt. The owner's archives all passed the match, so no
  earlier result changes.
- **A log is safe by its type, not by a check afterwards.** `say()` takes only `Word`, which can be made while the
  program is compiled and at no other time, and whole numbers. A path, a string read from a file or a decimal number
  doesn't compile, and a test holds that. The guard in the package stays for the two reports.
- For the text a fault is told by its kind and place alone. The number that a reader refused may be two letters.

### y1.17 A second names job: 13 numbers, two questions each

`2026-12-22` · METHOD · `#datapiler` `#roster` · refs: DP38, O59, y1.14, K376, K381, Lore's e308

- en-0048 asks about the ten numbers of y1.14 with Lore's other words, and about 134310, 138200 and 138300, which nobody
  could place. DP38 allows a job two questions a number, so the run of sisters isn't asked five by five: each number gets
  the two likeliest names that weren't answered no before, and the rest follows by what is left over.
- Lore's reading, LIKELY: 138700 to 139000 are Mary, Maureen, Amy and Polyanna in that order, one place off ours, and
  137200 and 139100 are Marais and Magnus the other way round.
- Rehearsed on invented names: DataPiler 0.2.43 takes the job, runs it and writes its share file.

### y1.18 The map's files and the text are read as the research read them; the expansion's placement files are version 74

`2026-12-22` · FACT (the owner's files, game 2.7.2.0; `devkit-map.json`, `devkit-text.json`) · `#devkit` `#map` `#text` · refs: O48, 0013 §12.3, y1.16, WHY§62, WHY§73, WHY§80, WHY§82, WHY§90, WHY§92, WHY§93, S7.9.c

- The base map's square, its three levels, the far view, the underground map, the tiles, the masks and the area images
  give the log's own measures again; 0013 §12.3 has them side by side. So the layouts of models, placement files
  (version 73), texture packs, images, masks, text tables and the binder in two files are facts for this version.
- **Version 74.** The expansion's three placement files say 74 where the base game's say 73, and the reader refused
  them, as it does any version it doesn't know. The scratch reader read the same files (WHY§92), so the fields it used
  very likely lie where they do in 73 (LIKELY). The reader now takes both and reports which; the check that each piece
  stands where its number says decides it at the next run.
- **The 48th image** is the northernmost square, column 12 and row 16. The search ended at row 15. The colours say the
  same: 48, 29 and 24 values where the log has 49, 30 and 24, and only that square holds the missing 0 (WHY§80).
- **Tiles.** 256 × 256, one level, BC7 for 2,844 of the 3,000 opened and BC1 for 156. GraceUI takes neither (K372), so
  the map needs a decoder for both, in the game's view and in the browser.
- **Leftover tiles.** 2,631 at 1,189 places on the base map's level 0, where WHY§73 has 2,319 at 877: the 312 more are
  the places without any mask entry, one tile each.
- **Placed parts in `m12_03_00_00`:** 357 of the types 2, 4 and 10, where WHY§93 counted 356 characters. One isn't
  explained; nothing rests on it.
- **Text.** 258 tables in six files, none refused, no broken place. The binder of the second expansion layer holds
  every table of the base's and the first layer's, with the same counts, and Smithbox shows only that one (WHY§2). So a
  reader opens the last layer there is: 78 tables of items and 50 of menus.
- **Time.** 1.5 s for the whole map check, 3,000 tiles included, and 49 ms for the text.

### y1.19 The second names job: nine of the thirteen numbers have their name, four hold none of our words

`2026-12-22` · FACT (the owner's own text, by DataPiler) · `#datapiler` `#roster` · refs: O59, DP38, WHY§1526, en-0048, y1.14, y1.17, Lore's e308

- **The sisters were shifted by one,** as Lore read it: 138700 holds `mary`, 138800 `maureen`, 138900 `amy` and 139000
  `polyanna`. **Two were swapped:** 137200 holds `marais` and `maleigh`, 139100 `magnus` and `beast`.
- 133100 holds `blackguard` and not `prawn`; 134310 `sanguine` and not `nerijus`; 138300 `flame` and not `monk`.
- **Still open, four numbers, each with a name that holds none of these:** 132000 (`roderika`, `girl`, `hood`), 110400
  (`twin`, `husks`), 147000 (`lionel`, `lionhearted`, `lion`) and 138200 (`amon`, `monk`).
- With y1.14, 99 of the list's 102 numbers have a name that fits, and so have two of the three beyond it.
- The answers are in `docs/research/eldenring/leads/name-check.json`, under `second`.

### y1.20 The next run: the expansion's map again, numbers in the event scripts, the spoken lines, and four names

`2026-12-22` · METHOD · `#devkit` `#datapiler` `#roster` · refs: 0013§12.3, WHY§1265, y1.11, y1.18, y1.19, DP38, en-0049, Lore's e316

- **Numbers in event scripts.** `devkit map --number N` unpacks every script it can name (the map numbers' patterns and
  the two that belong to no map) and looks for N as four bytes at a multiple of four. It takes no script apart, so a yes
  says that the number stands there, not what it is for. The check on the search itself is in the same report: how many
  entity numbers of the maps just read stand in the scripts. If few of them do, a no about the 13 rows says nothing.
- **Spoken lines.** `devkit text --talk PLACE` takes `world.talk_lines` out of Lodestar's reports, which a probe build
  leaves in `%APPDATA%\EldenNet\probe`, one folder a job, and says how many of the different line numbers have a text in
  the menus' tables of the last layer. Counts only: neither a line's number nor its text goes into the report or the log.
- **en-0049** has Lore's words for the four names left. DP38 allows two questions a number, so three words became two
  questions where they had to. Lore also asked how many words and letters two names have. DP38's answers are yes, no and
  no text, so that was left out. What stays open after this job is dropped.

### y1.21 The map's pictures as plain pixels: BC7 is exact, BC1 leaves the rounding open

`2026-12-22` · FACT (the formats), LIKELY (that the game's tiles decode right, until a run) · `#devkit` `#map` ·
refs: y1.18, K388, WHY§62, WHY§73

- **Sources.** Microsoft's public pages on BC7 (the format and its mode reference, read 2026-12-22) give the order of the
  fields, the widening of the ends, the weights and the rounding. They do not print the tables of partitions and of the
  pixels whose number is a bit shorter. Those are written down here from knowledge of the published format, and are
  proven by the comparison below, not by a page.
- **Checks.** A block of each of the eight modes with values worked out by hand; and Pillow 13, a decoder of its own:
  every mode with all 64 choices of the bits after it, 12,288 blocks in two sets, no byte different. No code was taken
  from Pillow, and nothing but that check needs it.
- **BC1** says "two thirds" and "one third" without a rounding, and decoders differ by a step: Pillow and FFmpeg do in
  a quarter of the random pixels. Ours gives the nearest whole number, at most one step from either.
- **Time.** About 0.6 ms for a tile of 256 by 256 in BC7 with Clang, here. All 1,681 places of the base map's level 0
  would be a second of one thread.
- **What the next run adds.** `devkit map` unpacks 200 tiles that the masks call whole, with their neighbours, and says
  how far the colours step across a border and within a tile. Rows count from below (WHY§62), so the upper edge should
  meet the next row's lower one; the report has the other way round as well, which should be clearly worse.

### y1.22 The second run: the expansion's map is read, no script names the 13 rows, and the spoken lines had no report

`2026-12-22` · FACT (the owner's files, game 2.7.2.0; `devkit-map.json`, `devkit-text.json`) · `#devkit` `#map` `#text`
`#roster` · refs: O48, 0013§12.3, y1.11, y1.18, y1.20, WHY§80, WHY§92, WHY§1265, K388, S7.9.c

- **Version 74** is laid out as 73 is, in every field this reader uses: 50 of 50 pieces of the expansion's square stand
  where their numbers say, with 4,177 assets, the heights and the far view's steps of WHY§92. Both versions are facts now.
- **The event scripts' path** `/event/mAA_BB_CC_DD.emevd.dcx` is a fact too, with the two common ones: 587 scripts opened,
  none refused. Whether there are others under numbers that weren't asked for isn't known.
- **The 13 rows** of the six names that no map places (y1.11) stand in none of the 587. The search itself works: of the
  243 entity numbers in the maps just read, 142 stand in a script. That control is about entity numbers, though. Scripts
  name characters by those, and none of the 13 is known to be one, so the 0 says that no script sets a row down by its
  number. It doesn't say that these characters never appear.
- **The 48th area image** is there, in row 16, and the colours are 49, 30 and 24 as in WHY§80.
- **The spoken lines are not answered.** The run found no `lodestar-found*.json` in `%APPDATA%\EldenNet\probe`. The
  report can't say whether the folder was gone or only empty of them. A next version should say which.

### y1.23 The third names job: 138200 is Arghanthy, 110400 the Two Fingers, 160000 the Twin Maiden Husks

`2026-12-22` · FACT (the owner's own text, by DataPiler) · `#datapiler` `#roster` · refs: O59, DP38, en-0049, y1.14, y1.19,
y1.20, Lore's e316

- **138200** holds `arghanthy`, and also `chief` with `guardian`: a person the roster lacked, on 2 rows.
- **110400** holds `two` with `fingers`. The roster had the Twin Maidens there, and that was wrong. They have **160000**
  (`twin`, `maiden` and `husks`), on 1 row. 160800 holds none of the words asked.
- **147000** holds `knight` and not `champion`, `lionel`, `lionhearted` or `lion`, on 2 rows.
- **132000** holds none of the five words asked in three jobs, so it is dropped, as agreed. Roderika keeps 132001 and
  132002. *Later (2026-12-24, en-0101):* it is hers, at the shack (y1.94).
- So every person of the list has a number whose name fits, but the one the list put at 147000. This was the last of these
  jobs; the answers are in `docs/research/eldenring/leads/name-check.json`, under `third`.

### y1.24 The reader as a library, and DataPiler reading the game's text through it

`2026-12-22` · METHOD (tested on invented installs; not yet run on the owner's files) · `#devkit` `#datapiler` `#text` ·
refs: O73, O75, O79, DP39, 0002§2.4, DataPiler's design 0003 and S101, K389, y1.20

- **The library** is `eldennet-devkit.dll` (feat/quarry 7f00b3b6): five plain C calls. None takes a path within the
  archives, gives a file or lists one. Only its own package's script builds it. The default build leaves it out, and
  every other package refuses it by its name and by what it holds.
- **DataPiler 0.2.44** loads it in a second Python process, by its full path, with the search for other DLLs held to its
  own folder and System32. An exception in the callback can't pass through native code: ctypes prints it and answers 0,
  which here means "go on". So the helper catches everything, keeps the first exception and answers "stop".
- **A path with a letter outside ASCII** is where the first Windows check failed: a program's `argv` comes in the ANSI
  code page. The library takes UTF-8 alone and answers a wrong call for anything else.
- **The newest binder is enough.** The second layer's binders hold every table of the base game and of the first layer
  as well (78 and 50 tables), so DataPiler imports those two and no older one. An older one could bring back a name that
  the game no longer shows.
- **The check on the owner's PC** is the import itself: Smithbox's export gives way only when every text is the same. The
  file that comes back holds counts for each table.

### y1.25 Who stands where, read from the placement files by the reader and kept in DataPiler's index

`2026-12-22` · METHOD (tested on invented installs), LEAD (where the two numbers lie) · `#devkit` `#datapiler` `#roster` ·
refs: O48, O59, DP8, DP39, DataPiler's S102 and DP40, en-0013, en-0050, y1.24

- **A character part's block** starts at the offset that the part record holds at 0x68. In it, the character's row is at
  0x0c and the talk number at 0x10. Both are leads. Job en-0050 reads the 699 rows that have a name number, and its
  answer is compared here with what Smithbox's link gave (`leads/named-census.json`, 546 placements on 174 maps).
- **A second check that needs no Smithbox:** in that census, every talk number above 0 (341 of 341) ends in four digits
  that follow from its map: the first four digits of a dungeon map's number, 6000 for m60 and 6100 for m61.
- **The library** (interface 2, feat/quarry 57081bd4) gives one map's characters when it is asked for that map, and still
  lists nothing. DataPiler 0.2.45 finds the maps by asking for each of the 32,216 numbers a map could have. On an invented
  install that takes under 3 seconds; the owner's real one will take longer.
- **Rejected: a job that lists every slot number of a few maps**, to learn who stands there. DP8 allows an explicit list
  of ids, but such a list is a pick by map under another name. It waits for the owner's answer to DP40.
- **Lodestar's spoken-line numbers are not used here.** The owner's condition of 6 December keeps those reports' values
  between their PC and Lodestar's own folder. The check runs on the PC, from the owner's files, and reports counts only.

### y1.26 A job may pick characters who can talk, or by map: the owner's answer to DP40

`2026-12-22` · DECIDED (the owner: "Allow both picks") · `#datapiler` `#roster` · refs: DP8, DP40, DataPiler's S103,
en-0050, en-0051, y1.25

- **Within bounds:** at most 1,000 characters by each pick and at most ten maps, for a whole job. Over that a job fails
  and says how many there are; it never hands over a part. Built in DataPiler 0.2.46.
- **First use:** en-0051 takes everyone placed on 60513600, 60130902 and 60523800, for Lore's question about the person at
  the festival. A placement holds no name number and no team, so a second job asks for those of the rows found here that
  the roster lacks. That one needs Smithbox's link, since the devkit doesn't read params yet.
- **Everyone who can talk** waits for en-0050's count: if there are more than 1,000, one job can't take them all.

### y1.27 Where a character part keeps its row and its talk number is a fact: 543 of 543 agree with Smithbox

`2026-12-22` · FACT (the owner's own files, game 2.7.2.0) · `#devkit` `#datapiler` `#roster` · refs: O48, O59, DP39,
en-0013, en-0050, y1.25

- **The proof.** For the 699 rows with a name number, the devkit's reader gave 543 placed characters. Each has the
  same map, entity, row, talk number and model as Smithbox's link gave in en-0013, and none is new. The rule on a talk
  number's last four digits holds for all 341 that have one.
- **Three are in Smithbox's list alone:** 1045362701 (row 20109410), 1036532700 (row 44909132) and 11002705 (row
  32000134). All three have -1 for the talk number and the model, so they are no character parts. LIKELY another kind
  of entry that names a row, such as a summon or an invasion.
- **What is there:** 34,459 placed characters on 522 maps, 9,089 of them set aside (part type 10). Of the 543 named
  ones, 77 are set aside.
- **Those who can talk** come to 1,337 placements, 341 of them named. That is over DP40's 1,000, so no job takes them
  all. en-0052 counts how many different characters they are.
- **Positions** are read from the same record, but no position was ever read through Smithbox's link, so nothing
  compares them. One spot supports them: two placements of the same person on neighbouring tiles (1044350700 and
  1044340710) lie 14 m apart across the tiles' border, at 256 m a tile.
- **Later (2026-12-22, y1.31):** the counts above are of the 1,097 maps the reader could read, not of every map: 218
  more were found and not read. The proof stands, as the 543 lie on maps that were read. Of the three in Smithbox's
  list alone, 1036532700 is on a map that was not read (60365300), so what it is stays open. The other two are as
  written.

### y1.28 The item texts read through the devkit are Smithbox's, letter for letter

`2026-12-22` · FACT (the owner's own files, English) · `#devkit` `#datapiler` `#text` · refs: DP39, DataPiler's design
0003 §5, y1.24

- 78 tables of the newest item binder: 20,278 texts, and every one is the same as in the import from Smithbox's
  export. None differs in spaces, and none is missing on either side.
- The newest menu binder has 50 tables and 24,938 texts. DataPiler had no earlier import of it, so nothing compares
  it. The same code reads both binders.
- So names and other item texts need no Smithbox any more. Params still do.

### y1.29 The unnamed person at the festival is very likely row 523290040, with name number 132900

`2026-12-22` · LIKELY · `#roster` `#datapiler` · refs: O59, Lore's e321, en-0006, en-0051, y1.26

- On 60513600 stands row **523290040** (entity 1051360715, talk 329006000), and the roster has no name for it. On
  60130902 row **533290040** is placed with the same talk number (entity 1052380320), and on 60523800 it is set aside
  (1052380715). Those are the maps and the row pattern of the festival's other helpers: 523… in the castle, 533… in
  the fight.
- A talk number's first three digits give the name number for the other people: 312 is 131200. So 329 points to
  **132900**. That name is in the base game's text, and no character row carries it (en-0006). So the two rows carry a
  number that shows no name, which fits the 21 rows whose number did not resolve.
- Not settled: whether the name at 132900 is the one Lore expects, and the two rows' own name number and team. en-0052
  asks both.
- **Later (2026-12-22, y1.32):** the first point is wrong about the talk number. 523290040, in the castle, has none.
  Only 533290040 has 329006000, on both of its maps. I misread en-0051.

### y1.30 The name at 132900 is the festival's person, by both words asked

`2026-12-22` · FACT (the name's words), LIKELY (that the two rows are theirs) · `#roster` `#datapiler` · refs: DP38, O59,
y1.29, Lore's e321 and e333, en-0052, en-0053

- en-0052 answered before it failed: the text at 132900 holds "lionel", and it holds "lionhearted". With the talk
  numbers' rule (y1.29) that name belongs to rows 523290040 and 533290040. Their own name number and team are still to
  be seen.
- 41 of the 43 unnamed rows on the festival's three maps exist in NpcParam (7,045 rows). Two do not; en-0053 shows which.
- **Who can talk:** 417 different rows, 451 different pairs of row and talk number, on the maps that were read. Each
  once, they are within DP40's 1,000, so en-0053 lists them, for Lore's question about rows the roster lacks.
- **Why it failed:** the job called a table `asked`, and those letters stand inside one of the game's names, so the
  guard's check 3 refused the share file. The check was right to. DataPiler 0.2.47 checks a job's own names before
  the first step.

### y1.31 218 of 1,315 maps are not read yet, and the counts given before did not say so

`2026-12-22` · FACT (the count), OPEN (the cause) · `#devkit` `#datapiler` `#map` · refs: DP39, DataPiler's S104, y1.27

- The run behind en-0050 and en-0051 found 1,315 maps. 1,097 were read, and 218 were refused as a form the reader
  does not know. The log said it; the share files did not, and y1.27 gave its counts as the whole game's.
- **What is known:** the reader refuses a placement file whose version is neither 73 nor 74, or whose head is another
  one, and a packed file of an unknown kind. The library gave the kind of fault alone, so the log cannot tell which.
- **What finds out:** the library 0.1.0-devkit.6 hands back the version, and what the known layout makes of the file.
  DataPiler 0.2.47 keeps those numbers from every job and logs them by version and area, with a yardstick: on maps
  that were read, a creature's row begins with its model's number (223 of 223 with a model above 1000 in en-0050 and
  en-0051), so another share on a new version means a wrong reading.
- Share files made while maps are unread now carry the note `maps_unread`.

### y1.32 The festival's person has no name number of their own, and 119 rows can talk without a name

`2026-12-22` · FACT (the numbers), LIKELY (who the two rows are) · `#roster` `#datapiler` · refs: DP40, O59, y1.29, y1.30,
Lore's e333, en-0053, en-0054

- **The two rows.** 523290040 (castle) and 533290040 (fight) both have name number 0. Their teams are 0 and 2, the
  same as the other people's rows there: 60 of the 258 named rows of 523… have team 0, and 65 of the 66 of 533… have
  team 2. So the roster can bind them by row alone, never by name number.
- **Why 132900 still.** Of 518 named nine-digit rows, 500 have the name number their own digits give: 533290040 gives
  1329, and its talk number, 329, gives the same. Against it: 533290000, of the same family, is named 132601.
- **Not in NpcParam:** 43741440 and 81000040, of the 43 asked for. The other 38 are creatures and helpers with name
  number 0, but for 90010000, which has 1500. Nothing there for the roster.
- **Who can talk:** 417 rows. 298 have a name, and **119 have none**. Those stand in 152 pairs of row and talk number.
  Some are more rows of people we have, such as eight whose talk and row both point to 110600. Others use one of 33
  talk groups that no named row uses, 700 to 706 among them.
- **For Aureliette's question:** a talk number that ends in 6000 is in the open world. Two unnamed creature rows with a
  talk group of their own fit that, 44920040 (221006000) and 41809050 (227006000). en-0054 asks where all 119 stand.
- All of this is of the maps that were read (y1.31).

### y1.33 Who the unnamed talkers are: Aureliette and the Great-Jar very likely among them

`2026-12-22` · FACT (the numbers), LIKELY (who they are) · `#roster` `#datapiler` · refs: O59, DP40, Lore's e339, y1.32,
en-0054, `leads/unnamed-speakers.json`

- **Not people.** 836 of the 996 placements belong to five rows with a talk number below 100000000. Row 10000000 with
  talk 1000 stands 467 times on 292 maps, row 10001000 with talk 2000 348 times on 236: fixtures, the first very likely
  the sites of grace. Whatever lists "characters who can talk" has to leave these out.
- **The rest:** 145 pairs of row and talk number, 115 rows, 160 placements. 29 pairs are only ever set aside, so they
  may never show.
- **Aureliette is very likely row 41809050** (talk 227006000, entity 1051560700, model 4180, map 60515600). On the
  Mountaintops and the snowfield the other unnamed talkers are the five regional voices below, two rows of 122800's
  family (one on the same map, 108 metres away) and a plain body with talk 610006000. This row alone has a creature's
  model, and no other row uses its talk group. Nobody named stands within 8 metres.
- **The Great-Jar is very likely row 44920040** (talk 221006000, entity 1047410700, model 4492, map 60232001, Caelid):
  a creature's model again, with a talk group of its own. The roster lists it as never speaking, and this row has
  a talk number, so that needs a look.
- **Voices of the regions:** 52 pairs in talk groups 700 to 706. Each group keeps to one region: Limgrave with
  Stormveil 700, Liurnia 701, Altus with Gelmir 702, Caelid 703, the Mountaintops 704, the underground 705, Leyndell
  with the graveyard 706. They share models 3660, 3661 and 4300, which no named row uses. The expansion has the same in
  group 450 (19 pairs, models 5240, 5830, 5840). LIKELY the ghosts who say a few lines: people without a name who do
  have lines of their own.
- **Group 430** (6 pairs, model 5740, expansion): each stands within 4 metres of a row named 141501.
- **Seven places with model 4450** (talk group 603, as 160300 has): not a person each. One stands on the same map as
  160300 and has the same talk number.
- **Bosses:** 17 pairs are rows we have from the boss slots. 21300033 and 36608033 stand on one spot with one talk
  number, so one is LIKELY the other's second shape.
- **Still nameless:** talk groups 303, 332, 607, 620, 621, 622 and 623, and 502010024, who stands where 131600 and
  120000 do.

### y1.34 The 218 unread maps are files of older versions, and no character was found in any

`2026-12-22` · FACT (the counts), OPEN (whether the known form holds in them) · `#devkit` `#datapiler` `#map` · refs:
y1.31, DataPiler's S104 and S108, en-0055

- **The versions,** from the owner's log: 51 (39 maps), 57 (46), 63 (20), 64 (30), 65 (21), 66 (18), 69 (23) and 71 (21).
  216 are squares of area 60, one is in area 11 and one in area 19. The 1,097 maps that read well are 73 (596) and 74
  (501).
- **What the known form makes of them:** 5,713 parts, 5,255 of them in version 69, and no character, neither placed nor
  set aside. The other seven versions have 1.5 to 3.6 parts a map on average. LIKELY leftovers of older builds.
- **What the log can't tell:** it adds up by version, so a file that could not be followed to its end looks like one
  with no part in it.
- **What finds out:** the reader takes a file of any other version when the file bears the form out by itself: it reads
  to its end, every model and part has the next number of its type, and every character stands with a character's model.
  The library counts what goes against each for every map, so 659,550 parts of the known versions test the rule in the
  same run. It also counts the models that are characters' by name: with none, no character can stand there.
- **The yardstick on the known versions:** 32,391 of 32,464 rows with a model above 1000 begin with their model's number.

### y1.35 The map's tiles through the devkit are the exported ones, pixel for pixel, and every map file is read

`2026-12-22` · FACT · `#devkit` `#datapiler` `#map` · refs: y1.31, y1.34, WHY§73, DataPiler's S107 and S108, en-0055

- **The tiles.** All 3,710 places where the game draws a tile (sheets 0, 1 and 10 at levels 0 to 2) were read, each in
  the variant its mask names. The owner still had Smithbox's exports of every one: the largest difference of any pixel,
  colour or alpha, is 0. So our own unpacking of BC7, the masks' rule and the list of tiles are right.
- **They meet.** Neighbours differ by about as much as two lines of pixels inside one tile do (base map, level 0, to the
  right: 9.3 colour steps against 9.1). The owner looked at the three maps drawn from them: they look right.
- **The older files.** The share file has no `maps_unread`, so no file was refused: the 218 maps of y1.34 bear the form
  out, and all 1,315 are read. The run's log, with the counts by version, isn't here yet.
- **What this closes:** S7.11.d's "tiles seen on the real files", and slice 3 of S7.11.e. y1.31's caveat ends for files
  made with DataPiler 0.2.50 or newer.

### y1.36 Where the map ends: two rectangles, and a shade round the maps underground

`2026-12-22` · FACT (level 1, seen and measured), LIKELY (levels 0 and 2, by WHY§76's scales), DECIDED (nothing outside
the map is drawn) · `#devkit` `#map` `#graceui` `#datapiler` · refs: WHY§62, WHY§73, WHY§76, G21, S7.12.c, DataPiler's S110,
en-0055, en-0056

- **The owner,** on en-0055's pictures (2026-12-22): "we just need to make sure we don't render those squares and other
  artifacts", then "yes the maps themselves look right, but we need to ensure we only render the map area and nothing
  outside".
- **What the tiles hold besides the map.** The base map and the expansion's lie on a dark ground: to the right and below
  on the base map, on all four sides of the expansion's. The base map's frame has a strip of that ground in its lower
  left corner too, a tile that touches no other at levels 0 and 1. Round the maps underground lies a flat black at an
  alpha of about 184 (LIKELY there to darken the map above), cut off in the squares of the tiles.
- **The two rectangles,** in map units from the top left of the frame: the base map from 0, 0 to 9,641, 9,114; the
  expansion's from 3,037, 1,870 to 7,909, 7,799. The sheet's edge shows in the pixels as a straight line at an alpha of
  200 to 246 along 80 to 99 per cent of its length, and the numbers lie two units or so inside it.
- **The rule underground:** a pixel is shade when no colour is above 8 and its alpha is below 230. On the real picture all
  of it is one area that reaches the picture's edge, but for nine single pixels at the joints of two pieces. Those are
  part of the map: a patch of at most one 4,096th of the tile counts as drawn.
- **The joints.** Where two pieces of the map meet, the game's pixels are a little see-through too, and one patch
  underground is so at 190. Whoever draws the map on anything but black sees them, so what is map is made opaque.
- **Where the rule lives:** in the devkit's library, so that DataPiler, the pages and GraceUI's map all get the map alone.
  `en_dk_tile` gives it by default, and says how many pixels there are to draw: 0 means that the tile can be left out.
  The tile as the game has it is for checks. en-0056 measures the lines at levels 0 and 2.

### y1.37 The map alone, seen on the owner's PC at every level, and the older map files hold nobody

`2026-12-22` · FACT · `#devkit` `#map` `#datapiler` `#graceui` · refs: O231, y1.34, y1.35, y1.36, en-0056

- **The pictures** (devkit.8, DataPiler 0.2.51): five of them, the three maps at level 1 and the underground at levels 0
  and 2 too. The base map and the expansion's are full rectangles with nothing see-through in them. The underground is
  two areas of map at every level (two of the three drawn pieces touch), with nothing apart from them. At its edge
  3 pixels of 9,192 are black at level 1, and none at the other two.
- **The rectangles hold at every level.** The lines measured at levels 0 and 2 lie where y1.36 has them from level 1:
  the base map's right edge in the pixels at 9,644 and at 9,640 to 9,645 units (cut at 9,641, by a pixel's middle), the
  expansion's top at 1,865 and at 1,862 to 1,867 (cut at 1,870). All of them fall outside the cut. So y1.36's LIKELY for
  levels 0 and 2 is FACT.
- **At level 2 more lines were found** (the expansion's columns 1708 to 1791 and rows 512 to 663). They lie outside its
  rectangle, in the fading ground, and go with it.
- **The older map files:** the 218 of versions 51 to 71 were read to their end. No model and no part is out of turn, so
  the known form holds in them, and none of them places a character. Six models in version 69 are characters' by name,
  with no part that uses them as one. This answers y1.34's open point: nobody is missing for want of these files.
- **The yardstick on the known versions:** 659,550 parts, none out of turn; 33 characters of 34,852 stand with a model
  that isn't a character's.
- **Time on the owner's PC:** 47 seconds for all 1,315 maps, 62 for the whole job.

### y1.38 The devkit's commands find the installed game by themselves

`2026-12-22` · DECIDED (Engine, K430) · `#devkit` `#launcher` · refs: O73, O75, 0013§2, c0e41862

- **`--installed`** stands in place of the executable's path or `--ask` on `keys`, `check`, `map` and `text`: the game
  that `launcher.toml` remembers, else the one in Steam's libraries. That is the launcher's own order, and it is the
  launcher's own code (`find_in_steam`, `resolve_game_path`, `read_config`), so the two can't come to differ. Only the
  registry's two values and the settings' folder are read by a few lines of the devkit's own.
- **Why:** a step that runs a devkit command inside another package (Lodestar's next, for the spoken lines) can't stop to
  ask for a file in a window.
- **Kept:** it reads and writes nothing there, opens no window, and says which of the two it was, never where. With no
  game to find it says so in one line and ends with 8. `en_devkit_cmd` alone links `en_launcher_core`; the reader, the
  trial and DataPiler's library do not, and the link rules hold it so.
- **Checked:** on invented settings and an invented Steam folder, on Linux and with both Windows compilers under Wine:
  every file there is the same afterwards, to the time it was written. Under Wine also the whole command, with the Steam
  folder's place in the registry and an accent in its name.

### y1.39 A spoken line's number is no text's number, and the game's loaded texts are the files' texts

`2026-12-22` · FACT (the counts), LIKELY (that the tables are the same) · `#devkit` `#lodestar` `#talk` · refs: S7.11.d,
WHY§24, WHY§1265, y1.20, y1.22; Lodestar's message 5

- **From the game's memory** (Lodestar, package 52, one talk): of its four lines, none has a number that is an id of any
  text table the game has loaded. Those are 129 tables with 130,992 ids.
- **From the game's files** (`devkit text`, the owner's PC, the same game version): the newest layer of the two English
  text binders, which holds the older layers' tables too, has 78 and 50 tables with 37,428 and 93,529 numbers: 128
  tables, 130,957 numbers. So the game has one table more loaded, with the 35 ids between, if the rest are the same.
- **So the check that y1.20 built has its answer:** against the files it would find those four lines no more than
  Lodestar did in memory. Nothing is left to run for it. It rests on four lines of one talk.
- **Where the number leads,** as a lead for Lodestar: to a row of the talk sheet, which has 10,309 rows, all but one with
  a message's number (WHY§24). The field that holds it can be found without anybody's layout: it is the one whose
  values are ids of the talk table (number 1, 59,587 numbers) in all rows but one.
- The devkit can't do that step from the files: it doesn't read the data tables (0013 §12.1).

### y1.40 The table of 35 ids is there: the game loads the files' text tables and one more

`2026-12-23` · FACT (the counts), LIKELY (that the ids themselves are the same) · `#devkit` `#lodestar` `#talk` · refs:
y1.39; Lodestar's message 6

- y1.39 left it open whether the 129 tables in the game's memory are the 128 of the files and one more. Lodestar looked
  for a table with the 35 ids between: exactly one of the 129 has 35, number 300 of the game's list. The talk table is
  number 1 in both, with 59,587 numbers, 51,300 of them without a text, in both.
- 130,957 and 35 make 130,992. The ids themselves were not compared, only counted.
- So a text that a tool reads from the files is the text that the game has loaded, for this version of the game.

### y1.41 The devkit's reader runs in a process of its own for the dashboard

`2026-12-23` · FACT (what the tests show), LIKELY (Windows' own part, until the owner's PC has shown it) · `#devkit`
`#dashboard` · refs: O73, O75, O78, 0013§13, proposal 0014; Engine's K437, K440, K443; d44871dd

- **Built:** `eldennet-devkit.exe` (1.0 MB) and `en_dk_messages`, the messages for both sides. It answers a self-test, which
  maps there are, one tile, a binder's text tables and one text, on invented games on Linux and with both Windows
  compilers under Wine.
- **A closed pipe is told in two ways.** Windows fails the read (`ERROR_BROKEN_PIPE`); Wine lets it succeed with 0 bytes,
  which on Windows means that the other side wrote nothing in one call. A loop that goes on after 0 bytes never ends
  under Wine. So 0 bytes count as closed on both, and whoever writes to the child must not make an empty write.
- **Setting the rights lower and having them lower are two things.** Wine answers "done" to the call and changes nothing.
  So the child reads its level back from the system and says in `ready` what it found.
- **A child that waits must go on reading.** It learns that its input closed only by reading, so it can't stop at 16
  waiting questions: the 17th breaks the rules and ends it.
- **One way to write a head** (the alphabet's order, no spaces) makes "a field given twice" and "a number written
  otherwise" one check: the head is written again and compared. The fuzz target holds the same for whole messages.
- **Left for the owner's PC,** with the first page: whether the archives and Oodle open with the lowered rights.

### y1.42 The ground's heights are worked out by the reader, and two checks owe nothing to how

`2026-12-23` · FACT (what is built and tested), LIKELY (all of it on the real files, until the run) · `#devkit` `#map`
`#graceui` `#datapiler` · refs: WHY§78, WHY§90 to §94, WHY§734; 0013§14; Engine's K452; DataPiler S111

- **Built:** the open worlds' ground as tiles of 65 × 65 heights, from the 1 km squares' models and, where those have none,
  from the far view, with a count for each tile of which it was; and the floor of a map under the ground by WHY§94's rule.
- **The checks are the game's own map and its own characters.** The map lit by the ground shows a shift at once; the
  characters say whether a height is right. Neither has a part in the reading. A picture of the heights alone would look
  convincing with a wrong scale or a mirrored axis.
- **Which way a floor faces is asked, not assumed:** the way of the corners that most characters stand on. A wrong
  assumption would have drawn ceilings, and drawn them well.
- **A wrong guess about a slow fuzzer, measured afterwards.** It made 23 to 34 runs a second. The guess was thin triangles,
  tried over every sample of their box; going row by row instead costs what a triangle covers and was kept, but the fuzzer
  stayed as slow. The time went into the test itself, which filled and counted whole sheets of 6.9 million samples. Without
  the count, and optimised, it makes 80 to 150.
- **A range check has to come before the arithmetic it guards.** Looking up a cell 2^40 rows away overflowed before the
  check refused it. The answer was right all the same; only the sanitizer said so.

### y1.43 The map lies on the edges of the world's own tiles; the formula in use was some 175 m off

`2026-12-23` · FACT (the measurement, and what the first run counted), LIKELY (why the banners misled; the rules made
since, until the second run) · `#devkit` `#map` `#graceui` `#datapiler` · refs: WHY§78, WHY§59, WHY§62, WHY§94, y1.36,
y1.42; 0013§14; en-0056, en-0057; DataPiler S111, S112

- **What was seen.** en-0057 lit the game's map by the ground that the reader found. By eye it fitted. Measured, the
  drawing lay beside its ground, by the same way everywhere.
- **How it was measured.** The edges of the drawn land, from en-0056's clean pictures, against the edges of the ground,
  moved over each other until they agreed best. Base map: 1.3 m east and 171.3 m north, a correlation of 0.228 against
  0.112 where it was; 33 windows apart from each other gave a median of 1.2 and 173.3, the middle half of them within 7 m.
  Expansion: 82.0 m east and 169.5 m north, 0.168 against 0.054, nine windows with a median of 81.1 and 168.5.
- **The formula: map x = X − 7,040 and map y = 16,512 − Z,** on both sheets: the two corrected fits fall within 5 m of it,
  and it needs no fitting. 7,040 is 27.5 × 256 and 16,512 is 64.5 × 256, the edges of the world's tiles of 256 m, which
  are centred on their numbers. So a tile of the sheet is a tile of the world: column c and row r from the north-west are
  28 + c and 64 − r. Drawn again with it, each coast lies on its own ground, on both sheets.
- **It takes the place of WHY§78's numbers** (7,041 and 16,688; 7,120 and 16,684). They stood in no code but the devkit's
  and DataPiler's, both corrected; EldenNet's projection and GraceUI's map page are to use the new ones. The rest of
  WHY§78 stands: the units, and the rule for the conversion rows.
- **Why its checks passed.** It was fitted on place names, taken to lie in the middle of their banners. LIKELY a banner is
  drawn some 175 units below its point, and the expansion's one banner to the side as well. All banners agreed with each
  other, which showed that they are drawn alike and not where. The other check, that every resting place lands on drawn
  land, could hardly fail: the land is kilometres wide.
- **The underground is not measured yet.** Its sheet is taken to share the frame, as its names lay as far from their
  banners as the base map's. en-0058 puts its eight caves there by the game's rows and shows it.
- **The heights are right where they can be checked:** 73% of the base map's characters stand within 2 m of the ground and
  22% above it, on what is built there. All eight caves have their floors' corners against the clock.
- **Counts had missed what a picture shows.** Squares of flat sea far below a mountain; a level plane some 3 km long that
  passed for a cave's floor; castles, whose ground is in maps of their own. The first rule for the squares, by how much of
  a piece's border meets ground, would have taken real lakes. The rule that was kept asks for the tiles' own straight
  edges, and was tried on the returned pictures before it was built.
- **For the map page:** the castles and the caves are put on a sheet by one call, with the places from the conversion rows.
  What is left without ground is mostly mountains that nobody reaches. How GraceUI draws a gap several tiles wide is open.
- **For WHY§78, when this is merged** (Engine's K460 asks for the line; that file is Engine's to write): "Later
  (2026-12-23): both transforms were off, by 176 m north and south and on the expansion by 80 m across as well. Map x =
  X − 7,040 and map y = 16,512 − Z on sheets 0, 1 and 10 (y1.43, measured on en-0056 against en-0057; the underground is
  shown by en-0058). The units and the conversion's rule stand."

### y1.44 A stand-in more lenient than the real thing hides the faults at the border

`2026-12-23` · FACT, METHOD · `#devkit` `#datapiler` · refs: y1.42, y1.43; DataPiler S111, S112, S113; en-0057, en-0058

- **Two jobs in a row failed on the owner's PC with every test green.** en-0057: the pictures of a real sheet end short of
  its frame, those of the stand-in did not. en-0058: DataPiler's helper declared a call of the reader in its old form;
  ctypes refuses that, and the stand-in, plain Python, took it.
- **Both sides had been tested, each against its own idea of the other:** the reader by its own tests from C++ and Python,
  DataPiler against the stand-in. Nothing ran the two together.
- **Now they run together before a release.** DataPiler's `tools/realcheck.py` puts the job that goes to the owner through
  its runner, its helper and the reader as compiled for Linux, on an invented game made with the writers of the reader's
  own test. Run on 0.2.54's call, it gives the owner's error. The stand-in also checks each argument as ctypes does.
- **What it can't show:** Windows itself, and what only the real files hold.

### y1.45 The map lies on its ground on all three sheets; the castles' turned pieces are asked of the characters

`2026-12-23` · FACT (what the second run showed), LIKELY (the rules made since, until the third; what the castles without a
floor are built of) · `#devkit` `#map` `#graceui` `#datapiler` · refs: WHY§78, WHY§92, WHY§94, y1.42, y1.43; 0013§14;
en-0058; DataPiler S114

- **The formula of y1.43 holds on all three sheets,** measured on en-0058. Base map: 0 m across and 5 m down, over 29 windows
  a median of 0 and 3; expansion: 1 and 5 m, over 11 windows 1 and 5. One pixel of the pictures is 8 m.
- **The underground shares the frame, and the game's rows put its caves right.** Edges don't serve there, as most of what is
  drawn has no ground. What does is how much lighter the drawn halls are than the rock round them, under the floors that the
  reader found: over all caves it is greatest where they lie, 0.68 against 0.38 at best elsewhere. Four of five places taken
  apart agree within 20 m; the fifth is drawn pale round a dark floor, and fits by eye.
- **Two underground maps have no row that leads to their sheet,** `m12_08` and `m12_09`, and among the castles `m10_01`. How the
  game places them isn't known, so the relief has no ground there. `m13_00`, `m15_00` and `m25_00` are left out as well: their
  rows put parts of them far from each other, and WHY§78's nearest base point is a rule for one position, not for a map.
- **Five castles have floors, six have next to none.** `m18_00`, `m20_00`, `m20_01`, `m21_00`, `m21_01` and `m28_00` have 16
  pieces in all, and no more than three characters of one stand on them. LIKELY they are built of the assets that their
  placement files put. For a map's relief that is no loss worth reading thousands of assets for; my advice is to leave
  those places flat.
- **Many pieces of the castles are turned,** 85 of the 315 of `m10_00`, and which way a turn goes was open (WHY§92). It is now
  asked as the winding is: both ways are gathered, and what more characters stand on is taken. en-0059 shows both counts for
  14 maps. If they all say the same, it becomes a rule and the asking goes.
- **What a picture showed again and no count had:** specks of some metres in the squares that are all sea, and a square of
  land 1,169 m wide round `m16_00` that passed for its floor. The count of its cells, twenty times another castle's, was the
  hint; the picture was the proof.
- **For WHY§78, when this is merged:** y1.43's line may say that the underground is measured too (en-0058), in place of "the
  underground is shown by en-0058".
- **A word of our own can hold one of the game's names.** Five lines of the exported log were left out for it. The check
  stays as strict as it is; the word went.
- **One end of the reader's process with the code 1 in place of 3,** once, under Wine, in a run of its test. The child gives 1
  only after it has said why, and it had said nothing; 2,819 more starts of the same case under Wine and 2,052 on Linux all
  gave 3. LIKELY it was Wine's own. The test now prints what came with such an end.

### y1.46 A turned piece goes with the clock; seven castles have floors; the relief gets a height everywhere

`2026-12-23` · FACT (what the third run showed), LIKELY (the filled gaps and the sea's slopes on the real files, until the
next run) · `#devkit` `#map` `#graceui` `#datapiler` · refs: WHY§92, WHY§94, y1.45; 0013§14; en-0059; DataPiler S114, S115;
Engine's K466

- **A turn about the vertical goes with the clock, seen from above** (x' = x·cos + z·sin, z' = z·cos − x·sin). en-0059 asked
  the characters of the six maps that have turned pieces: 183 stand on the floors turned so and 5 on the others, and the one
  map that said otherwise has a single such piece and one character. That closes what WHY§92 left open. It is a rule now
  and the asking is gone.
- **Two castles of y1.45 have a floor after all,** `m21_00` and `m21_01`: it is made of turned pieces, which the second run
  left out. So my LIKELY that they are built of assets was wrong for these two. Four stay without: `m18_00`, `m20_00` and
  `m28_00`, asked again, and `m20_01`, which wasn't.
- **A check by touch can be held up by rubbish.** A square of sea of some 1.5 km² on the expansion had passed for ground,
  because a speck of some metres touched it. With the specks left out it went by itself.
- **Marks of up to 60 m were left at the very middle of tiles without land,** about ten on the base map. They are the
  squares' own models of more than 32 m, so width alone doesn't find them; that they touch nothing, are small and lie at a
  tile's middle does.
- **A relief shows what a height map hides.** Tried on the owner's pictures before it was written: a gap left as a hole, and
  the sea ending at a tile's edge, are straight black lines in the light. A fill that is even over the whole sheet has no
  lines, and the sea has to give way for a kilometre; cutting it off there and filling moves the line, and blending two
  heights by the distance leaves creases. What works is one pull that fades with the distance, in the same reckoning that
  fills the gaps.
- **A sample with a height no longer means that ground was read there.** So whose ground it is goes beside the heights, and
  what asks whether a character stands on the ground goes by that.

### y1.47 The dashboard's first devkit page runs whole on an invented game; Wine takes a job's limits without keeping to them

`2026-12-23` · FACT (under Wine, on invented games), LIKELY (the lowered rights and the job's limits, until a run on the
owner's PC) · `#devkit` `#launcher` · refs: S7.12.k; 0013§13, 0014§7; O75, O76, O78, O79; Engine's K437, K440, K487

- **Tools › Devkit reads the game in a process of its own,** started, asked and ended by `eldennet.dll`'s main thread on its
  ordinary wakes. On an invented game the archives are open 0.1 s after the start and the self-test is done 0.1 s later. Each
  is one wake of that thread: the reader itself is faster than its caller looks.
- **Anonymous pipes can be used without a thread or a wait.** The writing end takes `PIPE_NOWAIT`, under Wine too, so a
  question that has no room is refused at once, and `PeekNamedPipe` tells whether an answer lies there. A look takes 4 MiB
  at most, so a flood holds nobody up.
- **Wine takes a job's limits and doesn't keep to them:** a process in a job that allows one process and 1 GiB started
  another and was given 1.5 GiB, and the job tells its limits as zero. That whoever holds the job takes the process with
  it was seen. So those two limits are asked for, and refuse the start when they can't be set, but only a run on Windows shows
  them hold; the test says so in its output instead of passing over it.
- **Wine also gives every process variables of its own,** whatever environment it was started with. The test leaves out those
  names alone, under Wine alone, and looks for a planted secret everywhere.
- **The agreement is a switch of the page, kept in memory.** Nothing of the game is touched before it, it is asked for
  again at each start of the dashboard, and taking it back ends the reader at once. A file that remembered it would have
  been one more thing to explain.
- **A DLL that nobody of ours can load here can be stood in for:** the page's test runs `eldennet.dll` over a `graceui.dll` of
  the tests' own, which plays a browser tab from a script. It covers all but GraceUI itself.

### y1.48 The first viewer: one text at a time, by its table and its number

`2026-12-23` · DECIDED (within O75 and O78), FACT (on invented games) · `#devkit` `#launcher` · refs: S7.12.k; 0013§13.4,
0013§13.7; O75, O78, O79; Engine's K440

- **Tools › Game texts has no search and no list of texts,** though either would be handy: both would hand over many texts
  at once, and O75 allows no bulk export. The tables are listed by number with their counts, a table opens at its first
  text, and Previous and Next step to the nearest number that has one.
- **A table's first text needs no question of its own:** asked for the lowest number there can be, the reader answers "no such
  number" and names the nearest one after it with a text.
- **Of several texts asked for in a row, the last is looked up and the others are dropped.** Only the last one would be
  shown, and the reader takes 16 questions at most.
- **When one of the two files can't be read, the page shows the other's tables** and says what is wrong with the first.
- **The log can't tell which text was read:** the page's commands are logged by their names alone, and the reader's
  question as "text", its time and "ok".
- **O78's line on the viewers stands on both pages and in the devkit's README, not in the commands' disclosure:** the commands
  show nothing of the game. Proposal 0002 §2.4 doesn't have the line yet.

### y1.49 The second viewer: the game's own maps on GraceUI's map block

`2026-12-23` · DECIDED (within O75 and O78), FACT (on invented games), LIKELY (GraceUI's side, from Grace's answer) ·
`#devkit` `#launcher` `#graceui` · refs: S7.12.k; 0013§13.2, 0013§13.7; O75, O78, O231; Engine's K440

- **A map's revision is what makes the tiles go.** GraceUI keeps a map's tiles in memory until the map's revision topic
  has a new number. So one is published when the maps are there, and one more when the reader ends, the agreement is taken
  back or Developer views go off. The reader ends five seconds after the last page closed, when nobody watches the topic
  any more: it is published all the same. *A lead: that GraceUI takes such a frame as it takes a watched topic's. Asked
  of Grace.*
- **Each opening of the game has a number of its own.** Without it, "Open my game again" could end one reader and start
  the next between two looks of the page's, and the old tiles would stay beside the new.
- **A tile nobody can draw is answered with none, never left to GraceUI's ten seconds:** GraceUI has eight requests in
  hand at most, so eight forgotten ones would stop the map for that long.
- **The tabs are named in our words,** since a tab's name is in the page data, which ships: the game's own names for its
  maps are its text.
- **The log counts the tiles** instead of naming each: a whole map is some thousands of them, and where the player looked
  is nobody's business.
- Not seen yet: the map on GraceUI itself. The tests play GraceUI's part from its header (each tile compared byte for
  byte); the graceui cases and the page lint are Engine's to run.
- **Later (2026-12-23):** the lead holds, by Grace's word (GraceUI 0.2.156): a frame with a new revision empties the map's
  tiles whether or not anybody watches, while the space is registered and the server runs. GraceUI compares the frame's
  own `rev`, not the number in its body; the page raises both.

### y1.50 The bar names' check: 81 of 108 numbers have their person

`2026-12-23` · FACT (game 2.7.2.0, the owner's own copy) · `#datapiler` `#roster` · refs: WHY§1647, y1.14, y1.23; O59;
DataPiler DP38; en-0060, en-0061; Engine's K482

- **83 yes and 90 no to 173 questions,** and no number without a name. The answers are in
  `docs/research/eldenring/leads/bar-name-check.json`, in the order of `bar-names.json`; the last two are Lore's extra ones.
- **81 of the 108 numbers hold the words of somebody on the list.** Two said yes twice: 902120001 is the same person's later
  form, and 904290520 holds both a person's name and the kind of knight they are.
- **Where two shared a model, the numbers part them** without a clash: 902130000 is Margit and 902130002 and 902130003 are
  Morgott; 904720001 is Godfrey's later name; 902110000 has the Beast Clergyman and 902110001 Maliketh.
- **Four subjects have no number among those asked about:** `foe:silver_double`, `foe:root_champions`, `tricia` and `hugues`.
  Gurranq is on neither of Maliketh's two.
- **None of these numbers is on an NpcParam row.** They are names of bars alone, so a row can't lead to them.
- 27 numbers hold none of the words asked. That says no more than that: a no may be a plural, a compound or another person.

### y1.51 The game's areas of the sites of grace: 54, and each has the number of a place name

`2026-12-23` · FACT (game 2.7.2.0), SPECULATION (that they are the regions a player would name) · `#datapiler` `#map` · refs:
O48; S7.12.c; DataPiler DP21, DP42, S116; en-0063, en-0064; Engine's K484

- **A grace's area number is a row of a table of its own,** as was only guessed before: 55 rows, each with the number of a
  place name and the tab of the travel list it stands under, 19 of them. One row has no grace.
- **419 of the 422 graces have an area.** They stand on 260 maps, and on 13 of these graces of two or three areas stand
  side by side. So a map's number doesn't always tell the area: there the nearest grace has to.
- **54 areas are about as many as the game's own regions and big dungeons,** finer than the tabs. The small caves have none
  of their own: their graces carry the area of the land over them.
- What is committed is counted: `docs/research/eldenring/leads/grace-areas.json` has each area, its graces and its maps. The
  rows stay out, and a name's number goes no further than a job that asks about it.
- To say which area is which, the names check could ask about place names within its old bounds. That is the owner's to
  allow (DP42).
- **Later (2026-12-23, y1.53):** "the number of a place name" said too much, in the heading and in the first point. The row
  holds a text's number, and which table of texts it belongs to has not been read. The owner has allowed the question.

### y1.52 The relief of both open worlds is whole on the owner's own copy

`2026-12-23` · FACT (what the pictures show) · `#devkit` `#map` `#graceui` `#datapiler` · refs: y1.46; 0013§14; en-0062;
Engine's K466

- **What y1.46 called LIKELY holds on the real files:** the gaps are filled without a hole, pit or line, the sea has no
  straight end, and the ten marks at the tiles' middles are gone.
- **A straight edge is left where the game's own ground has one:** the mountains of the north and the north-east are cut along
  tiles' edges, and nobody can go there. A slope like the sea's would be the same work again if it shows on GraceUI's relief.

### y1.53 The areas' names are asked about as 55 numbers, wherever they stand

`2026-12-23` · DECIDED (the owner, DP42: "Allow place names"), LIKELY (that they are among the menus' texts) ·
`#datapiler` `#map` · refs: y1.51; DP38, DP42, S117 (DataPiler 0.2.58); en-0065, en-0066; Engine's K496

- **A row of the areas' table gives a text's number and not its table.** The game has two that could hold them: the menus'
  own texts, and the names of places. The first is likelier. DataPiler looks in both, and its log says which tables hold
  the numbers, by number and count, so one run settles it.
- **The menus' table holds every word of the menus,** so it is not opened to the names check as a whole. What a job can
  ask about are the areas' 55 numbers and no other.
- Two jobs are with the owner: en-0065 (36 questions of Lore's on 26 bar names still open) and en-0066 (42 questions on
  36 areas, in Engine's words).

### y1.54 The great fights are read out of the event scripts, as numbers alone

`2026-12-23` · DECIDED (the owner, DP43: "Allow event scripts"), METHOD · `#devkit` `#datapiler` · refs: 0013§15; ER08§4.1;
DP43, S118 (DataPiler 0.2.59); en-0067; Engine's K496, K499

- **A bar and its fall are two events' work.** One event shows the bar and another settles the death, often one that every map
  shares. They are tied by the map and the character's number, so the reader hands over a row for each.
- **A step's numbers are only right once the event is started.** Most of these events are started with numbers of their own, so
  each is gone through as it is started. Read as it stands, the script would mostly say 0.
- **Which step sets a flag is the weakest lead,** so the reader doesn't rely on it: it hands over every act that looks like
  one, with its kind, and a kind has to set a flag with the fallen character's own number at least once.
- **The numbers bear themselves out.** At least half of the bars' name numbers have to be the game's names, or nothing is
  handed on; how many of the characters stand on that map, and how many fall in the same script, goes into the log.

### y1.55 The areas are the regions a player knows by name, and all but five of the bars' numbers have a name

`2026-12-23` · FACT (game 2.7.2.0, the owner's own copy), LIKELY where it says so · `#datapiler` `#map` `#roster` · refs: y1.50,
y1.51, y1.53, y1.54; S7.12.c, O59; DataPiler DP38, DP42; en-0065, en-0066; Engine's K484, K496

- **The areas' names are among the menus' own texts,** as y1.53 took for likelier: 37 of the 55 numbers in the base game's
  table and the other 18 in the expansion's. So the areas are what a player reads on the map's list of graces.
- **33 of the base game's 36 areas hold a word of Engine's.** That settles which is which where two lie on the same maps: area
  12020 is Nokron and 12070 the Siofra River, though both have graces on `m12_02` and `m12_07`.
- **Three hold none, and one is the other way round.** 12011 isn't Ainsel and 12012 isn't Rot, so LIKELY the two are swapped:
  12011 has two graces, 12012 five, one of them on `m12_04`. 15001 holds "haligtree" and not "elphael", so LIKELY 15000 is
  Elphael, whose own name has both words. 19000 has one grace, on `m19_00`, and isn't called after the throne.
- **22 of the 26 bar names asked about hold Lore's words.** With y1.50's 81 that is 103 of 108. The 36 questions had 22 yes and
  14 no, and no number was without a name.
- **903460310 is the crusader, 903460300 and 903460501 the warrior;** 904770600 and 904770601 are the kindred and not the
  gargoyles; 900000521 is Vyke.
- **Five are left.** 903664300 to 903664302 are the names for the model 3664, which stands for a boss in `m30_00`, `m30_05`
  and `m30_15`: SPECULATION, the shade of the catacombs. 900000601 is any human's; en-0067 will say on which map it shows.
  160700 wasn't asked about again.
- `foe:silver_double`, `foe:root_champions`, `tricia` and `hugues` are still without a number.

### y1.56 The event scripts give every great fight its bar and its flags, and bear out all the boss flags we had

`2026-12-23` · FACT (what the scripts of game 2.7.2.0 say, on the owner's own copy), LIKELY (that play does the same) ·
`#devkit` `#datapiler` `#roster` · refs: y1.50, y1.54, y1.55; 0013§15.5; ER05§7, ER07§3; O59, S14.3.f; DP43; en-0067; Engine's
K504

- **The scripts were understood:** 586 read, none refused, nothing out of turn. 242 of the 243 name numbers on the bars are the
  game's names, and 246 of the 260 characters stand on the map whose script shows their bar.
- **The 21 boss flags of ER05 §7 and ER07 §3 are all there,** each set by the fall of its own foe, and so are the catalogue's
  twelve. They were leads from lists on the web. The fall of Radahn also sets 9412, `story.festival_aftermath`.
- **A fall mostly sets its character's own number first, then a flag of the 9100s to 9200s and a third 52,000 above that one.**
  A foe of the open field often sets its own number alone. The ten foes in the open field's gaols set 9295 too, one flag for
  them all, so 9295 says nothing of who fell.
- **Morgott's fall sets Margit's flags as well** (10000850, 9100, 61100). So 9100 says that Margit is beaten or that Morgott is;
  only 9100 without 9104 says it of Margit.
- **Fifteen characters set another number than their own.** Four are EldenNet's: Radahn 1252380800, the fire giant 1252520800
  and Borealis 1254560800, each 200,000,000 above, and the mariner 1038520340, whose fall sets 1038520800.
- **Four of the five great foes without a bar have one now, by their place:** the warrior of light 904720002 (`m11_00`; the name
  check had said Godfrey), Gideon 132400 (`m11_05`), the silver double 903320000 (`m12_02`), the champions among the roots
  136100, 132500, 132900, 137100 and 137000 (`m12_03`), of whom 132900 is Lionel by name. The fifth, the shadow under the
  earth, LIKELY has no bar at all: none on `m12_01` is left over for it.
- **Three profiles too, LIKELY:** tricia 903700300, beside the misbegotten warrior in `m30_12`; hugues 903704520, in the gaol of
  `m60_49_39`; vyke 130401, in the gaol of `m60_53_56`. 900000521, which holds Vyke's name, is on no bar, nor is 900000601.
- What is committed is the 71 fights EldenNet uses (`docs/research/eldenring/leads/great-fights.json`). The other fights of the
  share file stay out, as DP43 says.
- **Later (2026-12-23):** en-0069 asks about the bars that only their place tells, the two of the catacombs' shades and y1.55's
  four areas: 23 questions, with Lore's words. The expansion's areas aren't asked about now, since no region of EldenNet's is
  there yet (Engine's K509).
  (en-0068, the same questions, stopped before it read anything: the guard refused the name of a table in the job, whose
  letters stand in one of the game's names. A job's own names are now held against those that have passed on the owner's PC.)

### y1.57 The last open names: every bar and every area of the base game is told by its own name

`2026-12-23` · FACT (the names of game 2.7.2.0, on the owner's own copy) · `#devkit` `#datapiler` `#roster` · refs: y1.55, y1.56;
O59, S14.3.f, S7.12.c; DP38, DP42; en-0069; Lore's words

- **All 23 questions of en-0069 are answered yes.** What y1.56 told by its place is told by its name now: Gideon 132400, the
  silver double 903320000, Tricia 903700300, Hugues 903704520, Vyke 130401. 136100, 137100 and 137000 each hold "champion" and
  "fia", and 132500 "rogier" and "sorcerer", so all five bars of `m12_03` belong to the champions among the roots.
- **903664300 and 903664301 are the catacombs' shades,** on `m30_00`, and on `m30_05` and `m30_15`. No entry of foes.toml is one
  of them.
- **105 of the 108 bar names of `bar-names.json` are matched.** The three that are left (160700, 900000601, 903664302) are on
  no bar in any script, so nobody will see them.
- **The four areas:** 12011 is called after the rot and 12012 after Ainsel, the other way round than K484's list had them; 15000
  is Elphael, and 15001 the Haligtree without it; 19000 is called after a platform. With that every one of the base game's 36
  areas is matched.

### y1.58 Where the scripts set EldenNet's flags: the quests' steps stand only for a time, and 130 isn't the castle's

`2026-12-23` · FACT (what the scripts of game 2.7.2.0 say, on the owner's own copy), LIKELY (that play does the same) ·
`#devkit` `#datapiler` `#quests` · refs: y1.56, y1.57; 0013§15.6, 15.7; ER07§2.1, 2.2, 4.3 to 4.7; O209; DP44; en-0070

- **179 flags were asked about and 172 are set by a script.** The seven that none sets are 104 (`story.hub_open`), 134, 136, 137,
  138 and 140 (`reached.` the manor, the capital, its sewers, the hidden tree, the crumbling city) and 3186 (`varre.stormveil`).
  The game's own program or a talk script may set them, so this is a reason to look closer and no proof.
- **130 (`reached.stormveil`) is set on `m60_54_53`,** by the event 1054532500. The graces on that map belong to area 65001, which
  is called after the flame, by the fire giant. So 130 isn't the castle's first visit, LIKELY. SPECULATION: it is the crumbling
  city's, `m13_00`, which is reached from there. 132 (`reached.raya_lucaria`) is set by the shared script's event 130, which says
  nothing of a place. With the five that no script sets, nothing here bears out ER07 §2.2's list of the places.
- **Every step of a character's own road is taken back.** All 27 of the catalogue's `state` flags with a number are taken back as
  part of a range, by the same event of their block that sets them (3119, 3199, 3619, 3679, 3699, 3959, 4719). LIKELY only one of
  a block stands at a time. So such a flag says where the character is now, and never that a step was once passed.
- **The festival:** 9410 and 9413 are set by the shared event 3040 and never taken back. 9411 is set by the same event and by
  1051363700 on `m60_51_36`, and 3040 takes it back, so it is right only while it stands. 9412 is set by Radahn's fall alone.
- **For good, each by one event:** 310 (910), 118 (900), 110 (901), 108 (35002500 on `m35_00`), and 181 to 187 (730).
- **Of the great foes' flags** only 9021 and 9295 are ever taken back. 9021 is set by 32 events and says nothing of who fell; 9295
  is the gaols' (y1.56). Eleven more are set in several places: Margit's three also by Morgott's fall, and 71301 and seven foes'
  flags of falls, each on its own map or that map's second one.

### y1.59 The reader comes inside DataPiler's update

`2026-12-23` · DECIDED (the owner's request) · `#devkit` `#datapiler` `#process` · refs: 0013§15.8; DP39, DP41, DP45, DP46

- **One zip from now on.** The owner: "can we make the datapiler updated have the devkit packs merged instead of being separate? if
  the devkit needs updating it will just do it along the datapiler update. From now on that is." DataPiler 0.2.62 holds the reader
  devkit.15 (interface 10; it reads as devkit.14 does) in a folder of its own, and the second drop box is gone.
- **Why in DataPiler's folder and not in the folder set in Settings:** an update that wrote to both couldn't be taken back as one,
  and the update helper of 0.2.61, which installs 0.2.62, writes only inside DataPiler's folder.
- **A reader that is gone is told as gone.** DataPiler doesn't look for an older one in the folder of Settings, because an old
  reader's refusal would hide that a protection program took the new one.
- **Open:** how a release made on GitHub gets the reader, and whether it should hold it at all (DP46).

### y1.60 Numbers for Ranni's and Melina's steps: most were in our own lead file

`2026-12-23` · LIKELY where the table says so, no step confirmed in play · `#devkit` `#quests` · refs: y1.56, y1.58; ER04§4.4; ER07§2.1,
4.8; O59; leads/npc-flags.json; proposal 0016§9; tracks.md §18; en-0050, en-0070

Lore asked for the numbers behind the two companions' steps. No new run was needed for what follows. `npc-flags.json` lists
Ranni's nine steps of progress in their order (items received, bosses, stages): 1042369411, 1034509410, 1034509416, 9130,
12027080, 400391, 400394, 12040800, 400393. The table reads them by their order and their maps.

| Step | Lead | How sure | Taken back? |
|---|---|---|---|
| `ranni.shadow_dead` | 400394, the item between the statue and Astel, which fits the key that the doll gives once the shadow is dead | LIKELY | not known |
| `ranni.pledged` | 400393, the last item of her road, after Astel, which fits the sword she gives for the ring | LIKELY | not known |
| `ranni.doll_answered` | none; LIKELY one of 3745 to 3748 or of the rest of her block, set by a talk script | not found | |
| `ranni.met_in_tower`, `in_service`, `blade_given` | 1034509410, 1034509416, 400391 | LIKELY | not known |
| `ranni.bell_given` | 1042369411 | SPECULATION: it may mark the talk at the church and not the bell | not known |
| `melina.accord` | 4680, which goes with the steed's whistle; she gives it as the bargain is taken | LIKELY | not known |
| `melina.burnt` | 118 set and 108 not | LIKELY; wrong for a Tarnished who takes the flame of frenzy after the burning, if the game allows that | by no event script; each is set by one event |
| `melina.forsaken` | 108 set and 118 not | LIKELY; it says nothing more once the Erdtree burns | as above |
| `melina.parted`, `token_given` | none; the numbers 4650 to 4699 are labelled as her conversation's | not found | |

- **The shadow itself, LIKELY:** the character 12010715 on `m12_01`, row 20108562, name 121610, Blaidd's model (2010). It is that
  name's one placement. That its own number is also the flag of its fall is a guess from what the great fights do (y1.56).
- **An item's flag says that the item was handed over,** so it can come a moment after the step, and never before it.
- **The same file has more.** Its steps name 171 flags for 23 characters, 52 of them such items' flags. The catalogue uses 18, most
  of them stages in the characters' own blocks, and none of the 52. 169 of its 230 rows have the number 0.
- **What a run could add:** which item each of the 52 flags belongs to (the item lots' rows, numbers only), and where scripts set
  and take back those that the catalogue takes up. The second is within DP44 once a flag is in the catalogue. Asking for every
  number of a character's block isn't, and would be the owner's decision.

### y1.61 Which item a flag belongs to, asked by the flag, and the range that a step is taken back with

`2026-12-23` · METHOD · `#devkit` `#datapiler` `#quests` · refs: y1.60; DP38, DP44, DP47, DP48; 0013§15.9; B59; K538

- **A question by the flag needs one run, by the item two.** The names check of DP38 asks about a number that the job knows. For an
  item handed over only the flag is known. So `check_items` goes from the flag to the item lot, from there to the item and its
  kind, and from there to its name, all on the owner's PC.
- **Lore asked for every number against every set of words, and that is more than the owner allowed.** A number may be asked about
  twice in a job (DP38, DP47). Spreading the rest over several jobs would keep to the words of that bound and not to its sense. Each
  of the 38 flags gets the likeliest set and the next one. The item's kind and number come back too, and tell more.
- **What DP47 lists is all that the table holds.** The first draft also gave an item's place within its lot. That was left out: the
  owner had not been asked about it.
- **Two asks of a peer went past DP44's bounds** (flags that EldenNet doesn't use yet, and a range's two ends). They were put to the
  owner as DP48 instead of being read as covered.
- **The lots' fields and the kinds' numbers are leads** (the paramdefs'). The job checks the fields first. A kind's names count only
  once half of all the lots' items of that kind have one.

### y1.62 The quest steps' items and stages: 9 of 21 item numbers hold and 12 don't, and every stage's number goes with the next one

`2026-12-23` · FACT for the numbers and the answers (en-0071, en-0072; game 2.7.2.0); the readings say how sure they are · `#devkit`
`#datapiler` `#quests` · refs: y1.60, y1.61; B59; DP47, DP48; O59; leads/npc-flags.json; 0013§15.9

**The runs.** en-0071 took 47 seconds: the same 586 scripts, 4,641 events and 17,762 runs as before, none refused. en-0072 took
46 seconds for 5,592 lots. All five kinds of item were borne out by their names (71 to 93 in a hundred). DP47's lead for the
kinds holds.

**The items.** "Holds" means that the item's name has the words that the step expects.

| Step | Number | Answer |
|---|---|---|
| `ranni.blade_given`, `ranni.pledged` | 400391, 400393 | hold: the statue, the sword |
| `varre.knighted` | 400032 | holds: the medal |
| `seluvis.potion_given`, `seluvis.letter_given` | 400140, 400143 | hold |
| `bernahl.hunt_offered`, `bernahl.hunt_done` | 400290, 400291 | hold: the letter, the reward |
| `fia.dagger_given` | 400331 | holds |
| `gowry.needle_in` | 400310 | holds: it is the needle and not the note |
| `melina.token_given` | **400001** (new) | item 8107 is the medallion, and this is its flag |
| `seluvis.draught_made` | 400148 | no: the draught is **400145**. 400148 has five items, four of them armour |
| `sellen.stone_given` | 400440 | no: her stone is **400100**. 400440 has item 4200, LIKELY a sorcery |
| `tanith.lord_told` | 400075 | no: the serpentbone blade is **400077** |
| `tanith.audience_offered` | 400077 | no: the cameo is **400078** |
| `tanith.first_letter` | 400072 | no. The first hunt's reward is LIKELY 400076 (item 4800, not asked) |
| `tanith.joined` | 400090 | no: item 8137, neither the key nor a letter. LIKELY 400072 (item 8134, not asked) |
| `sellen.first_master_told` | 400100 | no: that is the stone. The breaker of seals isn't found |
| `sellen.took_academy` | 400107 | no: a piece of armour in three lots. The blade isn't found |
| `ranni.shadow_dead` | 400394 | no: neither the key nor the statue (item 8146). The key isn't found |
| `patches.contract` | 400181 | no: item 8168, in two lots. The letter isn't found |
| `fia.clue` | 400333 | no: item 3361. The clue isn't found |
| `millicent.sisters_beaten` | 400323 | no: it is the prosthesis, so LIKELY the other road. The insignia isn't found |

- **`varre.last_trial`,** which had no number: both 400031 and 400033 hold the word for it. They are items 8154 and 8155, so LIKELY
  the cloth as it is given and as it comes back.
- **Tanith's road in order, LIKELY:** 400072 the key, 400073 and 400074 two letters (both hold the manor's name), 400075 the third
  letter, then the three rewards 400076, 400077 and 400078. 400090 LIKELY belongs to the invitation before all that. 400293 is a
  weapon and fits Bernahl's road, whose block has the numbers from 400290 on.
- **Ranni's doll, SPECULATION:** 400394 isn't the key, so by its place in the order it may be the doll as it is found, which is
  `ranni.doll_found`. y1.60 was wrong there. The shadow's own number, 12010715, stays the lead for its fall.
- **Lots 10xxxx and 11xxxx.** A lot 10NNNx mostly carries the flag 400NNx. Eight flags also stand in lots 11xxxx, mostly with the same
  item again (400037, 400107, 400181, 400189, 400293, 400294, 400312, 400323): LIKELY what someone drops when they are killed. If
  so, such a flag can be set without the step.
- **No script sets any of these 21, nor 4680 and 1034509410.** That was to be expected of items handed over in talk, and says
  nothing against them.

**The stages.** All 24 stage numbers of B59 are set by the one event of their block, and that event also takes the whole range
of stages back, LIKELY just before. So each is on only while someone stands there, and none can prove a step that is past.

| Block | Range taken back | Event |
|---|---|---|
| Jerren, Hyetta, Diallos | 3365 to 3377, 3385 to 3397, 3445 to 3457 | 3379, 3399, 3459 |
| Kenneth, Alexander | 3585 to 3587, 3665 to 3671 | 3599, 3679 |
| Fia | 4125 to 4137 | 4139 |
| Gowry, Millicent, Corhyn, Nepheli | 4165 to 4177, 4185 to 4197, 4205 to 4217, 4225 to 4237 | 4179, 4199, 4219, 4239 |

- **Fia's go in two more ways:** event 4079, that of D's block, takes 4125 to 4137 back, and event 12030709 on m12_03 takes back 4120
  to 4137, her friendly and hostile numbers among them. Neither sets one of the two stages asked about.
- **`ranni.bell_given`** (1042369411) is set by event 1042360711 on m60_42_36 and taken back by 3759, the event of Ranni's own
  block. It can't tell later that the bell was given.
- **`ranni.in_service`** (1034509416) is set by event 1034500733 on m60_34_50, and no script takes it back.

### y1.63 An item without a number is found by its name's words, not by guessing numbers

`2026-12-23` · METHOD · `#datapiler` `#quests` · refs: y1.62; DP47, DP49; 0013§15.10; B59

Lore named 20 more steps that come with an item. With the nine left from en-0072 and two gestures that makes 31 items, and only
eight flags to ask about. Within DP47 the others could only be guessed at, number by number. That would have shared rows that no
step needs, and a miss would have meant nothing. The owner allowed a question of words alone instead (DP49). Not found then means
that no lot has such an item, as far as the item's kind has names that DataPiler could check.

### y1.64 28 of the 31 missing items are found, each with its flag

`2026-12-23` · FACT for the numbers and the answers (en-0073, en-0074; game 2.7.2.0); which of several is a step's says how sure it is ·
`#datapiler` `#quests` · refs: y1.62, y1.63; DP47, DP49; B59; tracks.md; leads/npc-flags.json

Both jobs took under 50 seconds. en-0074 looked through 5,135 lots of what is dropped and found none of the 31 there: what an invader
leaves stands in the same table as what is handed over (`ItemLotParam_map`).

| Step | Flag | Item | Remark |
|---|---|---|---|
| `tanith.joined`, `tanith.first_letter` | 400072, 400076 | 8134, 4800 | both as y1.62 had them by order |
| `tanith.draught_given` | 400070 | 8128 | two lots |
| `ranni.shadow_dead` | 400159 | 8199 | the key. Its number is in Blaidd's row of ten, 40015x, not in hers |
| `ranni.doll_found` | 400394 | 8146 | y1.62's guess holds |
| `ranni.body_seen` | 34117500 | 8191 | picked up on m34_11. The same item is also handed over with 400392 |
| `ranni.bell_given` | 60110 | 8158 | LIKELY. The words also fit item 3080, picked up on m60_37_42 (1037427900) |
| `sellen.first_master_told`, `sellen.took_academy` | 400102, 400101 | 8169, 1070000 | |
| `patches.contract` | 400180 | 8167 | |
| `fia.clue` | 400334 | 8190 | |
| `fia.asleep` | 9502 | 8183 | two lots |
| `millicent.sisters_beaten` | 400480 | 2081 | LIKELY. Item 2080 fits too, with 520360, which looks like a boss's reward |
| `rya.invited` | 400090 | 8137 | |
| `prisoner.key_given`, `prisoner.finished` | 400380, 9504 | 8197, 8184 | 400308 is another item, 8193 |
| `albus.token_given` | 400130 | 8176 | also in a lot 11xxxx |
| `latenna.trusting` | 400410 | 204000 | |
| `gurranq.fed`, `gurranq.fit` | 400238, 400235 | 34040000, 65200 | the first gift and the fourth |
| `gurranq.calmed` | 400234 | 6820 | LIKELY: his flags run downwards, 238 the first and 235 the fourth, so the fifth is 234. 400231 (item 6830) would be the eighth |
| `irina.letter_taken` | 400080 | 8131 | also in two lots 11xxxx |
| `gostoc.key_taken` | 10007500 | 8010 | picked up on m10_00 |
| `kenneth.fort_retaken` | 400221 | 1150000 | the same weapon is also picked up on m11_00 (11007590) |
| `jar_bairn.setting_out` | 400460 | 2210 | |
| `yura.after_gully` | 1042377700 | 1040000 | lot 1042370700 |
| `yura.at_gate` | 1035467700 | 80200 | LIKELY: lot 1035460700 is built as the one above. The other two that fit are picked up in m31_19 |
| `boggart.prawn_seller` | 400300 | 8136 | LIKELY: it is also in a lot 11xxxx, and 400308 is of the same row of ten. Item 8130 fits too, with 400081 |

- **Not found:** the weapon for `yura.dying`, and the two gestures (`kale.howl_told`, `thops.key_given`).
- **A weapon that is handed over already improved can be missed.** 97 of the 337 weapon numbers in these lots have no name of their own.
  One of them, 16010007 in en-0072, looks like 16010000 improved seven times. So y1.63's "not found means no lot has it" doesn't
  hold for weapons, and `yura.dying` stays open. Asking for the weapon's number with each level settles it.
- **The next run,** when one is needed anyway: en-0075 asks for that weapon with each level, and for the places where scripts set or
  take back the flags of this entry and of y1.62.
  *Later (2026-12-24):* it also asks for the items of ten further steps of Lore's (sheet B59, last section), for 400230, which is
  LIKELY the ninth gift of Gurranq's row, and for the scripts that set the death flags 3443, 3463 and 4183: three more steps may
  go by them.

### y1.65 What switches a character on: 156 bodies ask a stage of their own quest, and ten numbers of the catalogue stand at the wrong step

`2026-12-24` · FACT for what the scripts ask (en-0075, en-0076; game 2.7.2.0); LIKELY for which step a stage is, by where the body
stands · `#devkit` `#datapiler` `#quests` · refs: y1.60, y1.62, y1.64; 0013§15.11; DP47, DP48, DP50; B59; tracks.md §4, §37; ER07§4.5

en-0076 took 91 seconds: 1,017 steps for 231 bodies of 220 rows. **The leads bear out** (0013§15.11 has the counts). A character's
block holds the four numbers of how they stand to the player, then one for each stage. Nearly every body asks both: it is switched
off while its stage isn't set, and on when it is. 156 bodies of 46 characters ask a stage, 100 of them one stage only.

**Wrong today.** ER07§4.5's labels come from an older state of the game, and the shipped one counts otherwise. The bodies say:

| Step | Has now | Should be | Body, and where |
|---|---|---|---|
| `blaidd.darriwil` | 3606 | 3607, LIKELY | 1044340710, by the gaol (`m60_44_34`). 3606 switches no body |
| `blaidd.sworn` | 3607 | 3609 | 1034500740, the tower's tile `m60_34_50` |
| `blaidd.searching` | 3608 | 3610 | 12020720, `m12_02`. 3608 switches no body |
| `blaidd.festival_wait` | 3609 | 3611 or 3612 | 1051360720, the red castle `m60_51_36` |
| `blaidd.after_star` | 3610 | 3613 | 1052380726, the field of the festival's fight `m60_52_38` |
| `blaidd.imprisoned` | 3611 | 3615 | 1044350700, the gaol's own tile `m60_44_35`; it asks 1044350715 too |
| `blaidd.mad` | 3612 | 3617 | 1034500741, `m60_34_50` |
| `alexander.festival` | 3668 | 3667 | 1051360705, the red castle. 3668 is his body on the field, 1052380706 |
| `corhyn.in_snow` | 4210 | 4209, while 11009554 is clear | 1051560720, `m60_51_56` |
| `corhyn.in_ash` | 4211 | 4210 | 11050710, `m11_05` |

4211 is asked by the body in the snow and by no body of his in the ash, so it is LIKELY `corhyn.lost`. `diallos.joined` has 3449; the
body at the manor asks 3448 or 3449, so the step is either of them.

**New numbers for steps that have none:**

| Step | Stage | Body | Remark |
|---|---|---|---|
| `corhyn.in_capital` | 4208, or 4209 while 11009554 is set | 11000725 | 4209 with 11009554 is then LIKELY `corhyn.riddle_answered` |
| `diallos.at_body`, `diallos.learned` | 3446, 3447 | 1037440700, 11100726 | |
| `bernahl.at_manor` | 3886 | 16000750 | |
| `rya.on_plateau` | 3426 | 1038500700, 1038510700 | |
| `rya.at_home` | 3427, 3428 or 3430 | 16000720 | which is which isn't told. 16000721 stands there instead by a rule of more than eight flags |
| `rya.asks_death` | 3429 | 16000722 | 16000723 takes its place once 3423 is set too, so it is her body after death, not `rya.woken` |
| `boggart.at_moat`, `boggart.dying` | 4146, 4147 | 1044520700, 1044520701 | 4147's stays when he is dead. His item agrees (400308) |
| `roderika.in_hold` | 3707 | 11100710 | |
| `roderika.tuner` | 3708, or 3709 while 11109279 is set | 11100711 | 3709 alone is a third place, 11100712 |
| `nepheli.at_village`, `nepheli.heartsick` | 4227, 4228 | 1034420700, 11100781 | the first only while 1035422160 is clear |
| `edgar.at_body` | 3408 | 1045340705 | 3405 and 3407 are his castle's |
| `hyetta.at_bellum`, `hyetta.at_door` | 3391, 3392 | 1036490700, 35000700 | 3393, `hyetta.maiden`, switches the second off |
| `devin.avenged` | 4066 | 12030710 | 4065 is the body by the falls, 12020710 |
| `yura.dying` | 3630 | 1039520701 | no map lot has the weapon at any level (en-0075), and none is needed now |
| `latenna.errand_done` | 4106 | 1047580705 | also 400411, LIKELY, the next of her row |
| `jerren.hunt_done` | 3371 | 14000717 | |
| `millicent.at_shack` | 4187 while 1050389266 is clear | 1050380706 | |
| `millicent.on_plateau` | 4187 while 1050389266 is set, or 4197 | 1038510705 | how 4197 and 1050389266 go together isn't clear yet |
| `millicent.at_windmill`, `in_snows`, `at_tree` | 4188, 4189, 4190 | 1042550700, 1051560705, 15000700 | 4191 and 4192 are the fight at the tree |
| `sellen.changed` | 3469 | 14000711 | 3468 is the academy won, 14000710 |
| `prisoner.freed` | 4246 while 35009315 is set | 35000715 | with 35009315 clear he is still in the Hold |

**The items of en-0075,** each FACT for the item and its flag:

| Step | Flag | Item | Remark |
|---|---|---|---|
| `gurranq.leaving` | 400230 | 10140 | LIKELY the step; he drops it when killed too, by the same flag |
| `rogier.named` | 400357 | 8172 | |
| `seluvis.scheme`, as its proof | 400141 | 2000 | |
| `jar_bairn.after_raid` | 400451, 400452 | 651000, 2913 | the mask falls when he is killed as well |
| `sellen.changed` | 400107 | 834000 | |
| `boggart.dying` | 400308 | 8193 | |
| `devin.gone` | 400348 | 2090000 | |

- **Not settled:** `sellen.at_body` and `sellen.in_puppet`. Her own body in the south (1041330700) stands on any of 3465 to 3469 until
  1041339259 is set, and then a second one takes its place. The body behind the manor (1034500705) stands on 3465 or 3466 and asks
  1034509256. So those two numbers tell more than the stage does.
- **Not found:** the two puppets of `seluvis.cellar_owned`. No map lot holds them.
- **The death flags:** 3443, Diallos's, is set by an event of the jars' village itself (1039443712) beside the game's shared one, so
  a death in the quest LIKELY sets it. 3463 and 4183 are set by the shared event and their blocks' own only.
- **The castle's beast** sets 9180 and 1043300800 in one event, so either tells `edgar.released` as well as the other. The lake's dragon
  sets 1043360800 by the shared event for such foes.
- **What a stage doesn't tell:** it is taken back at the next one (y1.62), so it says where someone stands now.
- **What the answer can't say:** some events ask a stage, switch the body off without it, and then go on by a road where it is asked but
  either way. There the switching off tells it, and the table says no more than that.

### y1.66 A step that asked for every map took 45 seconds, nearly all of it to open the same index blocks again

`2026-12-24` · FACT for the times measured here and for the owner's; LIKELY for what the 45 seconds were made of · `#devkit`
`#datapiler` `#performance` `#method` · refs: 0013§5, 0013§15.12; DP29, DP51; K348

The owner asked for more of the processor's threads in DataPiler. Before that, where the time goes: a look-up keeps nothing it opened
(K348), a map can have 32,217 numbers, there are seven archives, and each look opens about eight blocks. That comes to 1.3 ms for
each number, 42 of a pass's 45 seconds.

- **What it gained here:** 212 microseconds a number before, 1.1 with the rows' blocks kept open (one invented archive, one thread).
- **Threads alone made it slower.** The helper is Python, and only one of its threads runs Python at a time. With a callback for each
  record and a call for each number, four threads took twice as long as one. They help since the library answers for many numbers at
  once and copies the records into a buffer by itself, so that a thread stays in C while it works.
- **What stays open** is the table of buckets and the files' rows, in DataPiler's helper process alone, wiped at the end. A block
  that is opened for a file's key is not kept, but a block may hold the last rows and the first digests together.
- **Not measured:** the gain on the owner's PC. Their next log has the seconds and the number of threads.
- *Later (2026-12-24):* measured by en-0077 and en-0078: 0.5 seconds with 15 threads for a pass over every map, where it was 45.

### y1.67 The talk scripts can be read for the flags a job names, and five bodies in one cave are LIKELY Ranni's doll

`2026-12-24` · FACT for what was built and for the numbers of the bodies; LIKELY for the doll; SPECULATION for the scripts' form until the
first run · `#devkit` `#datapiler` `#talk` `#flags` · refs: 0013§16; DP52; sheet B59; K572, K577, K583; y1.65

The owner's "Allow talk scripts" (2026-12-24) was given in Lodestar's session and came here through peers; DP52 says so. 61 steps of
26 characters have no number, and most LIKELY happen in a talk. The reader now follows a talk script to each step that sets or
clears a named flag and tells which flags are asked on the way (0013§16).

- **The ways had to become cheaper.** The first version compared ways need by need. On an invented talk of 300 machines it ran into its
  own limit and lost most steps. One pass over two sorted lists tells the same, and the flags asked are kept only up to one more than
  a caller wants to hear of. The same talk now comes to its end, with 2,000 steps. The event scripts use the same ways, and
  their tests give what they gave.
- **A limit has to say what it drops.** When places were joined past a number in the order they were met, the ones that ask least
  were lost, and they are the only ones worth telling. Now those that ask most are joined.
- **A sweep read through `tail` tells nothing by its exit code.** A commit was made here on two findings that way. It was not pushed,
  and was put right before anything was.
- **The doll.** The list of unnamed speakers holds five bodies on map 12010000: 12010710 to 12010713 (rows 501060062, 501060162,
  501060262 and 501060362, talk 106101201) and 12010714 (row 501060462, talk 106111201). Their talks are in Ranni's block, 106, and so are
  those of 1034500711, 14000750 and 19000710. LIKELY the first five are the doll at the grace: four that wait and one that answers, by
  the two talks. en-0077 asks for `ranni.doll_answered`, and block 106 is where it would show.

### y1.68 A talk sets the flags of a conversation, never a stage: Ranni's steps in her tower, and why the other stages have to be asked of the events

`2026-12-24` · FACT for what the scripts set and ask (en-0077, en-0078; game 2.7.2.0); LIKELY for which step a number is, unless it says
otherwise · `#devkit` `#datapiler` `#talk` `#quests` · refs: 0013§16.7; DP44, DP50, DP52; sheet B59; tracks.md §18; y1.58, y1.65, y1.67

**No talk script sets or clears a stage.** 180 of the 191 flags are set by none of the 358 scripts, and all of the four-digit ones are
among them. This fits y1.58: one event of a character's block sets a stage and takes the others back. A conversation sets a flag of
its own, and that event LIKELY waits for it. So sheet B59's stages can't be told from the talks alone.

**Ranni in her tower,** the second script of block 106, LIKELY of the body 1034500710. Every step but the first asks her stage 3747.

| Flag | When it is set | What it LIKELY is |
|---|---|---|
| 1034509405 | an errand's flag of the Hold is set, and she has not taken the Tarnished in | `ranni.sent_away` |
| 1034509410 | no errand; or sent away before, and two more flags set since | `ranni.in_service`: her offer is accepted |
| 1034509411 | the very conditions of 1034509410 on the road without an errand, and again once it is set itself | the offer is declined. It opens the same offer again |
| 1034509415, 1034509413 | in her service, before 1034509412 and after it | told to meet the three, and the talk once they are met |
| 1034509416 | in her service, and 1034509417 set | a later talk in the tower; SPECULATION: her warning before she sleeps |
| 1034509406 | nothing is asked; the third script, LIKELY the body on the height, 1035420706 | the talk after the ring |

- **The catalogue has two of them one step off, LIKELY.** `ranni.met_in_tower` has 1034509410, which is the service. `ranni.in_service` has
  1034509416, which comes later. That she was met is told by any of 1034509405, 1034509410 and 1034509411. No talk
  clears one of them; whether an event does isn't known.
- **1034509412 and 1034509417** are set by no talk, so by an event.
- **The doll:** neither of its two talks sets a flag of sheet B59. So `ranni.doll_answered`, `ranni.past_told` and `ranni.wolf_told` rest on
  other flags.
- **`millicent.on_plateau`,** 1050389266, is set in two scripts of block 348, while her stage is 4187 and 1050389265 is set.
- **`sellen.at_body` and `sellen.in_puppet`:** no talk sets 3465 to 3467.
- **What would find the rest:** which flags the event asks before it sets a stage, and then which talk sets those. The first half is
  outside DP44 and DP50, so it is the owner's to allow (DP53).

### y1.69 What each stage of a quest waits for: one event a character sets them in order, each once a flag of a talk or a foe's fall is there

`2026-12-24` · FACT for what the scripts set and ask (en-0082 to en-0084; game 2.7.2.0); LIKELY for which step a number is, unless it says
otherwise · `#devkit` `#datapiler` `#talk` `#quests` · refs: 0013§17.6; DP53, DP54; sheet B59; tracks.md §18; y1.58, y1.65, y1.68

**The rule.** A character's stages are set, all but a few, by one event of the script that belongs to no map: the block's first number and 19, so
3759 for the block 3740. It sets the first stage while none stands, and each later one once the stage before it and one more flag are
set. That flag is mostly one that a conversation sets, else a foe's fall or a flag of a place. This bears out what y1.68 took as LIKELY.

**What that means for a step.** A stage is taken back at the next one, while no talk clears the flag behind it. So a step that is to
stay told is better read from the flag, and "where they are now" from the stage. Whether an event clears such a flag wasn't asked.

In the table a flag in **bold** is set by a talk, "any" means one of these, and the stage before is left out.

| Who | Stage, and what it waits for | What it LIKELY is |
|---|---|---|
| Ranni 3740 | 3746: 1042369411 · 3747: any of **1042369407**, **1042369410**, 1034509419, 3062 · 3748: **1034509416** · 3749: **1034509421** · 3750: 1035420150, from any stage · 3751: **1034509406** | 1034509416 opens her sleep: `ranni.asleep` is 3748. There 1034509421 follows on 1034509420. `ranni.drugged`: **1034509424** and **1034509425**, set together there once 1034509422 is, as Seluvis's death waits for the one, and 1034509421 can't come while the other stands |
| Ranni, the tower | 1034509412: **1034509410** while 9130 is clear · 1034509417: Seluvis's **1034509306**, and **1034509358** of block 224, and either **1034509205** of block 216 or 1034509412 clear | 1034509417: the three have been met |
| Seluvis 3560 | 3566: **1034509410** · 3567: **1034509416** · 3568: **1034509315** · 3569: **1034509424** or 1034509433, from any stage | Ranni's service, her sleep, his scheme told to its end, his death |
| Iji 3760 | 3766: **1034509410** · 3767: **1034509416** · 3768: **1034499242**, from any stage | Ranni's service, her sleep, his last talk. 3769 to 3772 are set by nothing |
| Rogier 3900 | 3906: 9101 or 10009610 · 3907: 9101 · 3908: **11109532** or Ranni's **1034509421**, from any stage; or 110 with 11109506 clear or with **1034509410** | `rogier.mark_sought`: **11109506**, said in 3907. `rogier.sleeping`: 3908 |
| D 4040 | 4046: 1045390800 · 4047: **1045399206** or 11109609, or any of 132, 3063, 3064, **1051439205** · 4048: 4120, 4125 and **11109625**, set by Fia's event 4139 | `d.comrade`: 11109625 |
| Devin 4060 | 4066: 4077, 4131 and 9502 · 4067: **12039005**, or 4077 and 4123 with 4128 or 4129 | |
| Sellen 3460 | 3466: 3369 · 3467: 9118 and **1034509256** · 3468: the same two, with 3363 or 7609 · 3469: **14009266**, and either **14009263** or **1044369228** | `sellen.in_puppet`: **1034509256**, said in 3466 by the body behind the manor. 3466 waits for Jerren's 3369, so it isn't `sellen.at_body`, which stays open |
| Tanith 3100 | 3106: 400073 · 3108: 16000800 and **16009208** · 3109: **16009246**, or 16000800 without 16009208 · 3110: **16009265** · 3111: 16009264 | 16000800 is the manor's lord |
| Rya 3420 | 3426: **1037429210** · 3427: Tanith's **16009208** or **1038519205** · 3428: **16009306** · 3429: **16009319** · 3431: **16009335**; or **16009328** without **16009327**; or 16000800 without 16009319 · 3430: more than eight flags | `rya.true_shape`: 16009306. SPECULATION: `rya.forgotten` is 16009327, which Tanith's talk asks beside 3423 |
| Edgar 3400 | 3406: **1043319206** · 3407: 1043300800 · 3408: **1043319207** or 1045342719, once Hyetta is past 3385 or both 3383 and 3385 are set · 3409: **1045349255**, or Hyetta's **1039409206**; back to 3407 by **1045349256** cleared | `edgar.letter_read`: 1043319206, which Hyetta's 3386 may wait for too |
| Hyetta 3380 | 3386: **1045349207**, and any of 3062, 3403, 9101, **1043319206** · 3387: at once · 3388 to 3393: **1039409206**, **1038419205**, **1038439206**, **1038439209**, **1036499207**, **35009209** | one talk a stage |
| Gostoc 3260 | 3266: **10009360** without **10009362** · 3268: both · 3269: 10000800 while 4229 is clear · 3270: 4229 | he goes where Nepheli goes |
| Nepheli 4220 | 4226: 9101 or Seluvis's **1034509305** · 4227: **11109909** · 4228: **1034429205** and 1035420800 · 4229: 9101 and 10009722 · 4230: **11109919** | 11109919: the potion is given, as Seluvis asks it too. `nepheli.restored`: **11109921**, which keeps the later stages open once 9116 is set |
| Boc 3940 | 3946: **1043379356** · 3947: **31159206** · 3948: 9118 and **11109808** · 3949: 9118 and **11109812**; both only while **1039409260** is clear | 1039409260 closes both roads, so it may be `boc.told_beautiful` |
| Millicent 4180 | 4186: **1050389255** · 4187: **1050389257** · 4188: **1038519257** and 1042550800 · 4189: **1042559205** · 4190: **1051569256** · 4193: 15000398, **15009206** and either 15009213 or Gowry's **1050389227** · 4191: 7610 · 4192: **15009211** · 4194: 7611 · 4197: **1050389266** | `millicent.armed`: 1038519257 |
| Gowry 4160 | 4167: Millicent's **1050389255** · 4168: 4193 · 4169: 4191 or 4192 · 4170: 4183 while neither of these is set · 4171: 7611 | `gowry.girl_healed`: 1050389255. `gowry.weeping`: 4170 |
| Corhyn 4200 | 4206: **11109859** · 4207: **1040529259** · 4208: **1040549205** · 4209: 11009555 · 4210: 9116 without **1051569361** · 4211: 9116 with it | `corhyn.draught_offered`: 1051569361. So 4211 is `corhyn.lost`, as y1.65 took it |
| The Hold's prisoner 4240 | 4246: **11109957** · 4247: **35009306** · 4248: 1045520180 · 4249: **11109959** · 4251: **35009326** | `prisoner.potion`: 11109959, said in 4248 |
| Gideon 3960 | 3966: **11109659** · 3967: 110; or 181 and 11109659; or Enia's **11109358** and his **11109660** · 3968: 9116 | `gideon.ambush_done`: 11109659 |
| Diallos 3440, jar bairn 3820 | 3443: 9122 in 3445 to 3447, or the village's event 1039443712 in 3451 until 1039449315 · 3826: 1039449258, and either 3663 or Alexander's **1043399313** · 3827: 1039449278 · 3828: 3443 and **1039449270** | |
| Hewg, Enia, Thops, Latenna | 3226: 110 · 3488: 110 · 3806: **1039399220** · 4106: **1036419209** | `enia.refused` LIKELY 3488. `thops.key_given`: 1039399220 |

- **Corrects y1.68:** 1034509416 isn't a later talk of no known use but the flag her sleep waits for, and Seluvis's and Iji's with it. An event
  (1034500733) can set it too. 1034509412 and 1034509417 are set by events, as was thought there.
- **Hardly a step needs two flags,** now that each has the flag behind its stage. Two are left, and in both the second flag goes back:
  `corhyn.in_snow` (4209, once 11009554 is clear again) and, SPECULATION, `ranni.absolved` (1034509424, once 1034509425 is clear again).
- **Rogier's mark is the errand** that makes Ranni send the Tarnished away: 1034509405 asks 11109506.
- **Melina: nothing.** No event script and no talk sets one of 4681 to 4699. Her accord, 4680, shows here only as asked: by the event
  1042360711, for Ranni's 3758. Her talks LIKELY lie in a script of the graces, or the game's own program keeps her steps.
- **58 of the 195 flags are set by no event script.** Nine of them a talk sets: 11109506, 1034509405, 1034509406, 1034509410, 1034509411,
  1034509413, 1034509415, 1034509431 and 1050389266. Nothing that was read sets Melina's 19, 3752 to 3757, 3759, 3769 to 3772, 4107 to
  4112, and 1034509402, 404, 407, 408, 409, 414 and 418 of the tower. The other six (60110, 9504, 10007500, 34117500, 11109518,
  1034509432) weren't all asked of the talks; items and the game's own program set such flags as well.
- **The named talks:** en-0084 tells seven whole. D's two and four rows of Seluvis's third passed its 500 rows. D's are in en-0081 with the
  doll's, whose rows aren't here yet. Of the three talks of block 106 that en-0081 asked for, one isn't there as a script.
- **A mistake of the reader, found here.** It had the last two kinds of a question about a range the wrong way round: "one of them is
  clear" where the scripts mean "one of them is set". The answers show it: a first stage would have waited for all the stages at once, and
  later ones for a thing that is always so. It is corrected (68615395), and the table above is read the right way. Of y1.65's 231 bodies five are
  touched, all of them Gostoc's block, and none of them stands in its tables.
- **My mistake in the first two jobs:** en-0079 and en-0080 failed at the end, as their table was called by a word that is in one of the game's names.
  DataPiler's own check of a job now refuses such a table before it is sent.
- *Later (2026-12-24, Lore's 36):* Lore set the numbers beside the order of the steps in the game and reads five otherwise, LIKELY each.
  11109625 is the dagger handed to D, and so 4048 his death; `d.comrade` stays open. 11109659 is Gideon's first greeting, not
  `gideon.ambush_done`. 11109959 is `prisoner.asks_curses`; the potion is LIKELY given later, SPECULATION 35009326. 11109506 is Rogier's
  second errand, the witch's mark, and `rogier.mark_sought` is his first, so that stays open. `gowry.weeping` is 1050389227, not 4170.
  Rya's stage 3428 is `rya.hint_ready`.

### y1.70 The doll's talk sets two flags, 12019271 and 12019273, and no talk that was read clears them

`2026-12-24` · FACT for what the script does (en-0081; game 2.7.2.0); LIKELY for what each flag means · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: 0013§17.6; DP54; y1.67 to y1.69; K593

- **The script** is the fourth of block 106. It asks 12019270 to 12019273 and 1045379208, sets 12019271 and 12019273, clears 12012716, and does
  nothing else with a flag. Of the two talks of the bodies near the graces (y1.67), 106101201 and 106111201, only one is there as a script. LIKELY it is
  the first, which four of the five bodies have.
- **LIKELY two talks in turn:** 12019270 lets the first begin and 12019271 says that it was heard; 12019272 and 12019273 do the same for the second.
  12019271 would then be `ranni.doll_answered`. An event has to set 12019270 and 12019272, as no part of this script does.
- **For telling the two apart in play:** 12019271 is a flag that is set once she has answered. Her talk in the tower asks none of the four.
- **1045379208** is asked by the script of block 216 as well (y1.69: before 1034509205), so LIKELY it says that Blaidd was met, and part of what the doll says hangs on it.
- **What would settle it:** which event sets 12019270 and 12019272, and what it asks. DP53 allows that question, and it goes along with the next run.
- **D's two talks** hold the same flags in the same order, 69 rows each. So which of them stands in the Hold makes no difference to the numbers.
- **Later (2026-12-24, from Lodestar's message 11):** the reading as two talks in turn is less sure, now SPECULATION. The wiki and Lore's notes (leads) give
  the doll a talk at each of three graces, and the script sets only two flags. So 12019271 and 12019273 may belong to the second and the third talk, with the
  first answer kept elsewhere or nowhere. Lodestar's job watches at all three graces which flag changes; en-0085, en-0087 and en-0089 ask what sets 12012716,
  12019270 and 12019272. LIKELY the five bodies stand in three groups, as three graces would have it.

### y1.71 A list with a bound has to show that it was cut: the reader now hands over one flag more than may be told

`2026-12-24` · FACT · `#devkit` `#datapiler` `#talk` · refs: 0013§17, §18.7; DP54 to DP56; S127, S128

- **What was wrong.** The owner allowed a talk's flags whole or not at all, 500 at most. The reader stopped at 500, and so DataPiler would have told the first
  500 of a longer list as if they were all; only a count in the log said otherwise. It was found while the job for the graces' talk was made, the one
  most likely to be long. The longest list told so far has 128 flags, so no answer was wrong.
- **What holds now.** The reader hands over 501 (devkit.22), and a list longer than 500 is left out whole. The same goes for any bound that promises "all or
  none": whoever counts must be able to see one more than the bound.
- **The invented game found a second one:** a talk that stands twice in one map's file made the job fail. Each script now counts as one of its own. Nobody knows
  whether the game has such a file.

### y1.72 Whether Ranni was met at the church: 1042369407 or 1042369410, and the second may come without her stage

`2026-12-24` · FACT for what the talk asks (en-0082; game 2.7.2.0); LIKELY for what it means · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: y1.62, y1.69; DP53; Lodestar's message 12

- **1042369407** is set in two places of the witch's talk at the church. Both ask 3746 set and 1042369407 itself clear, one with 1042369408 clear and one with it
  set.
- **1042369410** is set in four: with 3746 and 1042369407; with 3746 and 1042369408 while 1042369407 is clear; with 3746, 1042369407 and 1042369415; and with
  1042369401 set and 1042362734 clear, where **no stage is asked**. LIKELY the last is the road without the bell.
- **So "she was met" is LIKELY either of the two,** which is better than her stage: 3747 is set by either, but only while 3746 stands. No talk that was read clears
  them.
- **Not known:** what sets 1042369401, 1042369408 and 1042369415, and whether an event clears 1042369407 or 1042369410. Lodestar's job watches them in play. If it
  doesn't settle them, they go into the next run that is needed anyway (DP53, DP54).

### y1.73 The commit that a package names can be gone: devkit.22 was packed from one that was replaced before its first push

`2026-12-24` · FACT · `#devkit` `#datapiler` · refs: y1.71; 0013§18.7

- The library's README in DataPiler 0.2.69 names commit ae6de250. The branch has edd61609 in its place: one line of a test held an invented path on a drive that
  the privacy sweep takes for a real one, and neither commit had been pushed. The reader's own code is the same in both.
- **For next time:** sweep the repository before a package is made from it, not only before the push.

### y1.74 What starts the doll's two talks: 12019280 stands between them

`2026-12-24` · FACT for what the scripts ask (en-0085; game 2.7.2.0); LIKELY for what it means · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: y1.70; DP53; Lodestar's message 11 · *Later (2026-12-24, y1.83):* 12019273 is LIKELY her word after the shadow's fall, and the wolf is 12019265

- **The first, 12019271:** the talk sets it once 12019270 is set. Event 12010707 sets that, while 12012715 is set and 12019271 and 12019280 are clear.
- **The second, 12019273:** the talk sets it once 12019272 is set, and either 12019271 is set or 12019270 clear. So the first needn't have been heard. Event
  12010708 sets 12019272, while 12019280 is set and 12019273 clear.
- **The second has two forms,** one with 1045379208 set (Blaidd was met) and one without. So LIKELY it is her word on the wolf, and 12019273 is `ranni.wolf_told`.
  Four scripts of Blaidd's block set 1045379208.
- **12012716** is set by event 12010706 while 12019280 is clear, and cleared by the doll's talk in the second telling alone.
- **Not known:** what sets 12012715 and 12019280. LIKELY the first comes from the talk of the sites of grace (y1.77). Both are asked in the next run. Whether a third
  telling is kept anywhere, no script that was read says.

### y1.75 Steps that en-0085 and en-0086 settle: Enia's two, the prisoner's potion, D's second flag

`2026-12-24` · FACT for what the scripts ask (game 2.7.2.0); LIKELY for which step a number is · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: y1.69; DP53, DP54; tracks.md §16; Lore's messages 38 and 39

- **Enia:** 3486 waits for 182, which the catalogue has as two great runes held, so LIKELY `enia.second_rune`. 3487 waits for 11000500, a flag of the capital, so
  LIKELY `enia.refused`, and 3488, which waits for 110, comes after it. **This corrects y1.69,** which took 3488 for `enia.refused`. Both are set by event
  3499, each only while 3480 is set, and no talk sets them.
- **The prisoner beneath the capital:** 35009326 is set by his own talk alone, only in his stage 4249, right after the talk asks 3569, Seluvis's death. His last stage
  waits for it (y1.69). So LIKELY it is `prisoner.potion`.
- **D:** seven places in his talk set 1045399206 and six set 1045399205. Six are pairs that ask the same. The seventh sets 1045399206 alone, with 1045399209
  set. So 1045399206 doesn't prove 1045399205, unless 1045399209 does; the next run asks.
- **Latenna as a spirit:** the script of the body on m60_47_58 sets 1047589206 and 1047589205. The body in the west sets 1036419209, which her stage 4106 waits for, once
  1036419205 is set.
- **1039402710,** the lead to Boc's second talk: an event of the same shape on each of five maps sets it, while 3947 is set and 3943 and 1039409259 are clear.
- **Still without a script that sets them,** in the maps' files: 4680, 400001, 400100, 400102, 400140, 400141, 400410, 400460. The numbers near 400000 are LIKELY set by the game
  itself as an item is handed over. For 4680 see y1.77.

### y1.76 The icons need no new unpacker: all that were opened are BC7, at 1024 or 512 pixels

`2026-12-24` · FACT for what was opened, LIKELY for the rest (en-0088; game 2.7.2.0) · `#devkit` `#datapiler` `#images` · refs: 0013§18; DP55; K603

- **Icons:** 3,079 packs in high quality and 3,082 in low, 2,972 different numbers, and 220 packs whose name has no icon's number. Of 200 opened, all could be read: one
  image each, BC7, one level, 1024 × 1024 in high quality and 512 × 512 in low. The largest is 1,048,802 bytes. No pack lies in the place without a quality.
- **Characters:** 390 numbers, each with a pack in high and one in low quality. Of 200 opened, all could be read: 2,928 images in 133 forms, nearly all BC7, BC1 or
  BC4 with all their levels, 21 in BC5, two in plain pixels, and two of a format that the reader doesn't know (code 113). The largest pack takes 27,233,622 bytes, up to 4096 × 2048 an image.
- **So the leads of 0013 §18 hold,** and the page for the icons, when it comes, can use what the reader has. The characters would need BC4 and BC5 unpacked.

### y1.77 Some talks lie in no map's file, and the reader never looked for such a file: my omission

`2026-12-24` · FACT that they are in none of the maps' files (en-0087, en-0089); LIKELY for where they are · `#devkit` `#datapiler` `#talk` ·
refs: y1.33, y1.68, y1.69; DP52 to DP56; DataPiler S129

- **What was found.** All 358 talk scripts lie in the files of 35 maps. The talk of the sites of grace (1000) isn't among them, though 292 maps use it, nor are 106126000
  and 106111201, two of Ranni's bodies.
- **Why.** DataPiler asked for one file of talks for each number that a map can have. A talk that many maps share LIKELY lies in a file that is no map's. From 0.2.70 on
  it asks for those numbers too.
- **What that changes.** Where y1.68 to y1.75 say that no talk sets a flag, that holds for the maps' own talks alone. Nothing that was found to be set is touched.
- **The counts come out now.** In every run before this, 357 of the 358 scripts didn't come to two of the counts they state. With a copy of a script's first state looked
  for behind its states (devkit.21), all 358 come to all of them. So the form is read whole.

### y1.78 The talk of the sites of grace is found, in the one file that is no map's, and it sets the rest flag 9000

`2026-12-24` · FACT for what the scripts are and do (en-0090 to en-0095; game 2.7.2.0); LIKELY for whose they are · `#devkit` `#datapiler` `#talk` `#flags` ·
refs: y1.33, y1.70, y1.77; DP52 to DP56; DataPiler S129; DESIGN's S6 · *Later (2026-12-24, y1.82):* `melina.own_choice` is LIKELY 11009276, and `melina.at_forge` 1054539216

- **One such file is there, with 7 scripts,** which makes 365. All of them come to the counts they state. The graces' talk (1000) is in it. LIKELY all seven belong to
  block 0, as the seventh script of that block is among those that set a flag.
- **9000 and 9020:** the graces' talk sets both and clears both. So 9000 as the rest flag, which EldenNet's `GraceRested` stands on, has its place in the game's own
  files. It asks 9001 in many places and never sets it.
- **Melina's own talk is LIKELY the seventh script of block 0.** It alone sets 4680, her accord, and 4681. Both are set where 110 is clear, 4652 and 4653 are set and 4681 is
  clear. 4680 also comes without 4653 and 4654, once 4655 and 1042379200 are set.
- **How she comes at a grace:** the graces' talk sets and clears 24 flags that LIKELY each stand for one thing that she has to say, by the map where it is said. All but
  one have one or two flags beside them, one to three numbers on, that it asks and never sets: LIKELY that it was heard. By the areas of the graces on those maps (`grace-areas.json`), LIKELY:

| Step of ours | What she has to say | That it was heard, one of |
|---|---|---|
| `melina.plateau_told` | 1038509250, `m60_38_50`, on the plateau | 1038509251, 1038509252 |
| `melina.own_choice` | 1054559200, `m60_54_55`, in the mountains | 1054559201, 1054559202 |
| `melina.at_forge` | 1054539210 and 1054539215, `m60_54_53`, by the flame | 1054539211, 1054539216. Hewg's talk asks 1054539216 too |

- **Still set by no script that was read:** 4682 to 4699, 400001 and 60110; Ranni's 3752 to 3757 and 3759; Iji's 3769 to 3772; Latenna's 4107 to 4112; and 1034509402, 404, 408 and 414 and
  1042369402. 4699 is asked by the graces' talk.
- **Corrects y1.70 and y1.77.** The doll's script is that of talk 106111201, not 106101201: en-0091 asked for the first and for 106126000, and got the same list as en-0081.
  106101201 and 106126000 are in no file. That fits y1.67: four bodies that wait, and one, 12010714, that answers.
- **DP56's question is answered:** one talk, 248 rows of the 500 allowed.

### y1.79 The doll from the grace to her first telling, and what starts her second

`2026-12-24` · FACT for what the scripts set and ask (en-0090, en-0095; game 2.7.2.0); LIKELY for what it means · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: y1.70, y1.74, y1.78; DP53, DP56; Lodestar's messages 11 and 13

- **The graces' talk sets ten flags of hers:** 12019255 to 12019258, 12019260, 12019261, 12019265, 12019266, 12019275 and 12019276, and clears none of them.
- **The way to the first telling:** 12019257, set at a grace; then event 12010705 sets 12012715 while 12019280 is clear; then event 12010707 sets 12019270; then the doll's own
  talk sets 12019271. So 12019257 is LIKELY the try that she answers.
- **12019265** needs 12012712 set, 12012713 clear, 12019257 and 12019260 set, and 1045379208 set (Blaidd was met).
- **12019280 is set by event 12010706,** the same that sets 12012716, and it asks no flag but 12019280 itself. So what it waits for is no flag: LIKELY a fall or a place.
- **What is taken back:** 12019270 by event 12010707 and 12019272 by event 12010708, each while the telling behind it wasn't heard. No script that was read clears 12012715, 12019271, 12019273 or
  12019280. So **her first answer, 12019271, LIKELY stays** once the shadow has fallen.
- **12012717 and 12019281** are set by no script that was read.

### y1.80 Ranni: how she comes to the church, and which of her flags last

`2026-12-24` · FACT for what the scripts set, clear and ask (en-0092, en-0095; game 2.7.2.0); LIKELY for what it means · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: y1.68, y1.69, y1.72; DP53; O245; Lodestar's message 13 · *Later (2026-12-24, Lodestar's 17, FACT by the flags in the owner's game):* 1034509410 stands for both characters who have finished her road, 1034509405 and 1034509411 for neither. At the church 3745 gives way to 3746 with
  3759 and 1042369415, 1042369407 comes with the gift, and 1042369410 at the end of the second talk, when 1042369415 goes

- **At the church:** event 1042360711 sets 1042369411 once Melina's accord, 4680, is set and nobody rests at a grace (9000 clear). Her stage 3746 waits for that (y1.69). While 3745
  still stands, her stages' event 3759 sets 1042369415 with it. Her talk takes 1042369415 back at its end, once 1042369407 is set.
- **1042369408** is set by the same talk while 1042369407 is clear. LIKELY the bell was not taken at once.
- **1042369401** is set by the shared event 90005704 while 3746 stands. In the tower the same event sets 1034509401 while she is friendly and not dead. SPECULATION: she was attacked. Then event
  1042360712 sets 1042369410 and 3758 without a word from her. So 1042369410 doesn't prove a talk, and **1042369407 is the better number for "met at the church"**. This
  corrects y1.72, which took the road without her stage for the one without the bell.
- **3758** is set by seven events at the church, the tower and two more of her places, each time she has done what she does there. LIKELY it means that she has gone from sight.
- **1034509419,** one of the four that open her stage 3747, is set by event 1034500731, which asks nothing but itself.
- **1034509420** is set by her talk in the tower while 3748 stands and 3747 doesn't, 1034509422 and 1034509425 are clear, and either 1034502745 or 1034509429 is set. **1034509422** needs 3748 without 3747,
  and 1034502745 and 1034509424 clear. The talk itself clears it again.
- **Which last:** of 1034509405, 410, 411, 416, 421, 424, 425, 1042369407 and 1042369410 only **1034509425** is ever cleared, by event 3759, in stage 3748. It asks 3740 to 3743 on the way, LIKELY as her anger is
  one of these. So 1034509425 LIKELY says that she is angry now, and 1034509424 that she once was. That bears out y1.69's guess for `ranni.absolved`: 1034509424 set and 1034509425 clear.
- **What "no script clears it" leaves open:** steps whose flag could not be told (60 in the talks, 1,815 starts of events with too few numbers), and the game's own program at the start of a new journey.

### y1.81 Steps that en-0091 to en-0094 settle: Sellen's true body, Iji on the gaol, and what the others wait for

`2026-12-24` · FACT for what the scripts ask (game 2.7.2.0); LIKELY for which step a number is, unless it says otherwise · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: y1.69, y1.75; DP52 to DP54; tracks.md; Lore's messages 39 and 40 · *Later (2026-12-24, y1.84):* `iji.wolf_gaoled` is LIKELY 1044359255, and 1034499241 `iji.wolf_freed`; the open steps are settled there

- **`sellen.at_body`: 1044369221.** Her talk sets it in stage 3465 once 9130, the general's fall, is set, with 1044369209, 1044369227 and either 1044369225 or 1044369229 set, and 1044369222 clear. That is the step that waits for the general. Three more
  ways ask 1044369211, which no talk that was read sets.
- **`iji.wolf_gaoled`: 1034499241.** Its question, 1034499247, opens with 1044359255, a flag of the gaol's own map, and closes once Blaidd is both mad (3617) and dead (3603).
  `iji.told_of_death`, 1034499242, is borne out: its question needs both of these. `iji.wolf_freed` is SPECULATION 1034499239 or 1034499240, and `iji.sent_by_wolf` SPECULATION 1034499212.
- **`gideon.cast_out`: 11109676 or 11109678.** Each answers a question of its own, 11109675 and 11109677, and the second comes only when the first isn't open. The talk asks Nepheli's stages
  4228 and 4230 right before them. His two first greetings are 11109658 and then 11109659. 11109665 waits for the second Great Rune. `gideon.ambush_done` stays open: 11109656 is asked in his
  talk and set by none.
- **`jar_bairn.asked`: 1039449255 or 1039449256.** `jar_bairn.asleep`: SPECULATION 1039449258, which stage 3826 waits for and which his talk asks and doesn't set.
- **`hewg.task_named`: 11109206.** In the list of his talk the falls of six great foes are asked right before it.
- **Seluvis:** `seluvis.pupil` and `seluvis.cellar_owned` stay open. In 3567 every question needs 1034509312. The third of his talks was left out of en-0084 for want of rows.
- **Boc:** 3946 waits for 1043379356, set in 3945 after 1043379355. 31159206 needs nothing but 3946. 11109808 needs 11109807, and 11109805, 1039409258 and 1039409261 clear. 11109812 needs nothing but 3947. 1039409260
  (`boc.told_beautiful`) needs 1039409258 or 1039409261, and his talk clears both of these again. So the golden needle has no lasting flag yet.
- **D:** 1045399208 and 1045399209 are set in 4046 under the very conditions of 1045399205 and 1045399206. They tell nothing new.
- **Latenna:** event 1047583703 sets 1047589210 on the map of her errand's end, while 4100 and 4106 stand.
- **Enia:** 11000500, which 3487 waits for, is set by event 11002500 of the capital, and it asks no flag.

### y1.82 Melina's own talk: what opens each thing she says, and which flag says that she said it

`2026-12-24` · FACT for what the scripts set and ask (en-0096, with the order in en-0090; game 2.7.2.0); LIKELY for which step a number is · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: y1.78; DP52, DP53, DP56; tracks.md

- **y1.78 is borne out.** The seventh script of block 0 sets all the flags that stand beside the graces' 24, and no other script but Boc's and block 318's sets one of those asked about. So the graces' talk
  offers, and Melina's own talk says that it was heard.
- **What opens an offer** is mostly a region: event 90005771 sets and clears a flag while the player is there, and asks nothing. The offer then waits for that flag and for its own
  "heard" flag to be clear (LIKELY, from the order in which the graces' talk asks them; it asks too many for the reader to tell them whole). Two don't go by a place:

| Step of ours | Offered by | Opened by | Heard |
|---|---|---|---|
| `melina.plateau_told` | 1038509250 | the region 1038502710, the first on the plateau | 1038509251 and 1038509252, under the same conditions |
| `melina.own_choice` | 11009275 | **1049539207,** which block 318's talk sets in 3631, where the voice speaks from the hunter's body | **11009276** |
| `melina.at_forge` | 1054539215 | LIKELY the forge's own region | **1054539216,** which the same talk also comes past when it is set: the question can be put again |
| none: LIKELY after Enia's word on the thorns | 11009270 | 11109387, which Enia's talk sets | 11009271 |
| none: in the mountains | 1054559200, 1054539210 | regions there | 1054559201 and 1054559202; 1054539211 |

- **This corrects y1.78,** which took the step `own_choice` from the map alone. The step is said after the voice was heard, and only one offer waits for the voice.
- **1049539207 changes one more of her talks,** the one on `m35_00`: 35009356 is set with it, 35009357 without it.

### y1.83 The doll speaks at three graces and in the tower: her past is 12019260, the wolf 12019265, and 12019280 is the shadow's fall

`2026-12-24` · FACT for what the scripts set and ask (en-0090, en-0096; game 2.7.2.0); LIKELY for what it means · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: y1.70, y1.74, y1.79; DP53, DP56; O242, O244; tracks.md §18 · *Later (2026-12-24, Lodestar's 17, FACT by the flags in the owner's game):* both characters who have finished her road have 12019255 to 12019257, 12019270 to 12019273 and 12019280, and a new one has none. 12019260
  stands for one of the two and 12019265 for neither: these two talks can be passed by. 12012710 comes on arrival at its grace and goes on leaving

- **Where she can be spoken to:** 12012710, 12012711 and 12012712, set and cleared by events 12010700 to 12010702 of map 12010000, and 12012713 by event 1034503740 of her tower. None asks another flag. LIKELY each says that the
  player is at that grace.
- **The three tries** are 12019255, 12019256 and 12019257, each once the one before is set. They ask for no grace in particular. So her first answer can come at any of the three, as O242 has it.

| What she says | Flag | What it asks |
|---|---|---|
| her first answer | 12019271 | 12019257, by the way of y1.79 |
| `ranni.past_told`, at the second grace | **12019260** | 12019257 and 12012711. Two forms, with Blaidd met (1045379208) or not |
| `ranni.wolf_told`, at the third | **12019265** | 12019260, 12012712, and Blaidd met. Without him she never says it |
| in between, again and again | 12019258, 12019261, 12019266 | the last one heard, and that the next can't be told here |
| in the tower | 12019275, then 12019276 | 12012713 |

- **12019280 is LIKELY the shadow's fall.** The graces' talk takes the doll as gone once it is set, and as back once 1034509406, the talk after the ring, is set too. That is how O242 has it. It asks 400394,
  the doll found, beside them.
- **Corrects y1.74:** 12019273 isn't `ranni.wolf_told`. It is LIKELY what she says once the shadow has fallen, in two forms, by whether Blaidd was met.

### y1.84 The last steps from the talks: Iji, Gideon, the jars' child, Gostoc and Seluvis

`2026-12-24` · FACT for what the scripts set and ask (en-0096 to en-0100; game 2.7.2.0); LIKELY for which step a number is, unless it says otherwise · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: y1.69, y1.81; DP52 to DP54; tracks.md §11, §16, §17, §22, §32 · *Later (2026-12-24, Lore's 42):* 1034499241 is LIKELY his answer on why the half-wolf is in the gaol, not `iji.wolf_freed`.
  Lore finds two talks of his on the half-wolf, that one and the news of the death, and none on the release. The scripts fit: one question opens after 1044359255, and no other of those read is left for a release.
  *Later (2026-12-24, Lodestar's 18, the owner's game):* 1034499242 comes right after his last line on the death. 1034499241 and 1044359255 were clear throughout, which fits: the question that ends in 1034499241 needs 1044359255, and it
  closes for good once 3603 and 3617 are both set, as they were at the end

- **`iji.sent_by_wolf`: 1034499212.** 1044349256, which Blaidd's talk sets in 3607 after the fight at the gaol, is asked right beside it.
- **Iji on Blaidd, once the general has fallen (9130):** until Blaidd was spoken to in the gaol, his question ends in 1034499239, or in 1034499240 when 1034509412 is clear. Then
  1044359255 is set by the fifth of Blaidd's talks, and one question is left, which ends in 1034499241. After it comes only the news of the death. So **`iji.wolf_gaoled`, "spoken with in the gaol", is
  1044359255 by itself, and 1034499241 is LIKELY `iji.wolf_freed`.** This changes y1.81. The question has two forms, by 1034509433, and what sets that isn't known.
- **`gideon.cast_out`:** Nepheli's own talk sets 11109923 in 4228, where she sits in the hall, and that is the telling. Gideon's answer to it is 11109678. 11109676 answers her earlier talk, 11109906, in 4226.
- **`gideon.ambush_done`:** event 11100680 of the Hold sets 11109656, which asks no other flag: LIKELY the attack is over. His answer to it is 11109680.
- **`jar_bairn.asked`: 1039449255,** which closes his first talk. **`jar_bairn.asleep`** has no flag of its own: he sleeps from then until 3826. 1039449258 is set by no script that was read.
- **`hewg.task_named`: 11109206** is borne out. It is set in 3225, once any one of six great foes has fallen.
- **`gostoc.caught`: 10009356,** set with 10009362 while 10009512 is set and 10009514 clear. Once he trades (10009514), his talk goes one way with 10009356 set (10009353) and another without it (10009351, 10009352).
- **`seluvis.pupil`: 1034509312.** In 3567 his talk goes through 1034509310 and 1034509311 as long as something is missing, and at once to 1034509312 when it isn't. Every question of his waits for it and for 1034509313.
- **Seluvis's other talks:** 307036000 is there as a script, but asks four flags that every talk asks and sets none.
- **`seluvis.cellar_owned` is open.** SPECULATION 1034509328, whose question opens on 400146, or 1034509338, which follows 1034502726. What item 400146 belongs to and what sets 1034502726 would
  settle it. It goes with the next run that is needed anyway.
- **Closed by Lore (its 41):** Boc's needle, which no lasting flag tells, and Latenna's voice.

### y1.85 When the doll's entry stands in a grace's list: at three graces until 12019280, and in the tower after 1034509406

`2026-12-24` · FACT for what the script asks (en-0092, en-0096; game 2.7.2.0); LIKELY that what is left over is her entry · `#devkit` `#datapiler` `#talk` `#quests` ·
refs: y1.80, y1.83; DP52, DP56; Lodestar's message 16; O242 · *Later (2026-12-24, Lodestar's 17, FACT by the flags in the owner's game):* borne out both ways, for one character two minutes apart: no entry at the first grace with 12012710 and 12019280 set, an entry in the tower.
  *Later (2026-12-24, Lodestar's 18, the owner's game):* 12019275 comes at the end of the first talk in the tower, 12019276 at the end of the second, and later talks set nothing more. 12012713 is on only while the player is there

- **The graces' talk has five ways past her,** each with 9001 and 1042369415 clear: 400394 clear; 12019280 set with 1034509406 clear; none of 12012710 to 12012712 set with 1034509406 clear; 12019280 set with 12012713
  clear; and none of the four places set.
- **What is left over** is one rule. She has an entry once she was found (400394), and either at one of the three graces under the earth (12012710 to 12012712) while 12019280 is clear, or in the tower (12012713) once
  1034509406 is set.
- **The owner's look fits it.** Late in the witch's road the entry stood at the grace in the tower, and not at the one by the river (told by Lodestar, 16).
- **In the tower** the talk sets 1034509407 with nothing asked but the place. It sets 12019275 the first time. It sets 12019276 whenever 12019275 is set, also when 12019276 is set already, so that is what she says from then on.
- **1042369415** keeps her silent everywhere while it is set. It comes with 3759 (y1.80), and the witch's own talk takes it back.
- O242 isn't touched by this: it lets EldenNet's doll talk in more places than the game's own entry does.

### y1.86 The icons' viewer: a broken pack is an answer and not a fault, and levels follow from the size alone

`2026-12-24` · METHOD · `#devkit` · refs: O78; 0013 §18.8; y1.76; K655

- **A fault for one broken pack would trap the page.** Previous and Next go by the numbers beside it, and a fault carries none. So a pack that can't be read has its reason in its own answer,
  with both numbers. A fault is left for the list itself.
- **`levels` is a function of width and height,** in the header that both sides include. The file's own count is told beside it, for the page's table alone. So the two sides can't disagree
  on which tiles there are, and the check on the answer holds the two to each other.
- **A level's side is rounded down,** as in the files themselves. When the reader makes a level, the last pixel of a row or a column stands for the odd ones left over, else a thin line at the right
  or the bottom edge would vanish.
- **One tile at a time is enough, even for a large image:** the blocks under it are unpacked in strips, so memory stays small. Only the smallest level of a very large image with one level is slow (7 s at 16,384 a side, here).

### y1.87 A picture of a model takes a tenth of a second without a graphics card, so the reader can draw it and keep the shape to itself

`2026-12-24` · METHOD (tried on invented triangles) · `#devkit` · refs: O75; O78; O213; S7.12.k; S17.3.i; 0013 §19

- **Tried here:** a bumpy ball of 2 million triangles as a picture of 512 pixels a side, drawn twice as large and halved, takes 89 to 97 ms on one thread; 100,000 triangles take 41 ms, most of
  it for the empty picture.
- **So the page needn't have the shape.** A page that draws for itself would get every corner and triangle, one step from a file of the model, which O78 rules out ("never exported"). It would also
  need drawing in 3D that the dashboard doesn't have. A picture from the reader needs neither, and the same code can make a step's picture later (S17.3.i).
- **Not known:** how large the owner's characters are, and whether some pieces of a model hang on a joint. 0013 §19.4 has the count that would tell.

### y1.88 The comparison of EldenNet's live reading with the game's files (S7.11.i) has been overtaken, and is worth its cost only after a game update

`2026-12-24` · LIKELY · `#devkit` `#datapiler` · refs: S7.11.f; S7.11.i; DP36; ARCH §7.5; gal/layouts/2.7.2.0-ww.toml

- **It isn't blocked any more:** the recording's form as built (schema 1) is numbers only, and Workshop's switch writes one.
- **But what it would check is confirmed already.** It was planned before Lodestar's rounds. Since then a character's row, model, entity and block, the tables of numbers and the tables of text are
  marked confirmed in the layout, by surveys that share no code with the reader.
- **After a game update it would earn its place:** a new layout has to be believed again, and the placement files say, for each character met, which row, model and map belong to its entity number.
  So the two parts wait for the first update (put to Engine in QY114).

### y1.89 The gate counts one player and doesn't ask whether it is the player; random starts against a known truth show it, and show the start-up mend no laxer

`2026-12-24` · FACT (on the fake game) · `#devkit` `#gate` · refs: O230; WHY§955; QY116; QY117

- **Method:** 400 random starts of the reader on an invented game whose truth is known (title, loading, world, how many players), objects missing or replaced at random, and every reading held against that
  truth. The 400 take two seconds, so they can run with every change to the reader or the gate.
- **With the classes told:** 460,220 readings, none judged clean outside the title or a world of one; the gate shut within 231 ms of a change.
- **Without the managers' classes, as the shipped table is:** 50 readings of worlds with two or three players were judged clean, because one non-empty entry in the set of players is enough. The gate did not open by
  one. Asking that the one entry be the main player brought the 50 to none, in a copy.
- **What a start-up test should hold besides:** an object that empties for half a second in a good world, a body without a name, a number of the screen's that no round has met. Each switched something
  off for the session.

### y1.90 The reader and the core tested together: a corrected identity is lost in the core, and "told once" has to be forgotten at the title

`2026-12-24` · FACT (on the fake game) · `#devkit` `#gate` · refs: y1.89; ARCH§9; QY117; QY120

- **Method:** the fake game's reader feeds its messages and snapshots straight into the core's step, with no store. Each side has a suite of its own, and neither sees what the other does with its answer. 250 random
  starts take seconds.
- **A second character told by the first one's name:** when the reader corrects itself in the world, the core takes the new identity only at the next loading screen. Until then everything is kept under the
  wrong key. A test of the reader alone passes. In a copy, letting the core leave the world when the identity told is another one mends it.
- **The same character again:** the core forgets who it was at the title. A reader that remembers what it told so as not to repeat it, and tells nothing for the next world, leaves the core at the title for good, with
  every group read and no banner. What was told is therefore told anew for each world.
- **A screen's number that no round has met** takes the core out of the world for as long as it lasts, which ends a talk (the talk's end by reading, the phase seen).

### y1.91 One reading dropped as torn costs five seconds of EldenNet, so a torn reading is read again at once; the share in the real game is not known yet

`2026-12-24` · FACT (on the fake game) · `#devkit` `#gate` `#lodestar` · refs: y1.90; WHY§319; WHY§1352; WHY§1359; ARCH§5.1; QY121; QY122; K680; wip/start 26d3f25a

- **Why it costs so much:** on a thread of our own a reading can catch the game changing a structure, and is then dropped. The next one is marked with a gap, the gate shuts on a gap, and opens again after five
  seconds. Awake over half an hour of quiet play, by the share of readings torn: 0.1%, 94%; 0.5%, 77%; 1%, 58%; 2%, 36%; 5%, 7%. Every group reads well meanwhile, so nothing says why.
- **The mend (Engine took it):** a torn reading is read again at once, twice at most, inside the same period, so that no period goes unseen and the gate's rule stays as it is. Awake 100% at every share above. Only
  for torn ones: a lifecycle change held for its second sighting would confirm itself if it were read again at once.
- **Not known:** how often the real game tears a reading. The full reading has not run on our own thread there yet. The log now counts readings good, torn, held and lost, which will tell after the owner's next run.
- **Still five seconds:** a blip of the screen or of the characters' object that lasts one reading, and a core more than two readings late. Engine leaves both until a real run gives numbers.
- **The whole start-up mend, checked with the same rig:** 250 of 250 random starts end awake for the right character (166 before it), and no call was allowed beside others in 400 random starts, also with the
  statics changing under up to one copy in fifty.
- **A trap in such a rig:** the harness wrote the screen's number through a static that it had just emptied itself. The fake game then still stood at the title while the harness thought it was loading, and the gate
  looked wrong when it was right. What is changed under a reading has to be put back before the rig writes again.
- **Kept as a test:** `tests/seam` (`en_seam_tests`) runs the reader and the core together in under a second. Each of three deliberate faults (no second reading, an identity never corrected, a gate that takes two
  players for one) fails exactly one of its cases.

### y1.92 A made world smaller than the game's hid a fault that would have kept EldenNet asleep for good: the reader ran out of copies at every fourth reading

`2026-12-24` · FACT (on the fake game, at the game's sizes) · `#devkit` `#gate` `#lodestar` · refs: y1.91; O209; WHY§458; ARCH§5.1; QY124; QY125; QY126; K684; test/start-read b801f754

- **The fault:** a reading may make 512 copies, and one that needs more is dropped whole. Every fourth reading looks up the watched flags: 192 of them in 34 groups, each group looked for from the root of the
  game's tree of 11,928, some fourteen copies a group. That is about 500 copies beside the 98 to 306 of the rest. So one reading in four was dropped, the next had a gap, and the gate never opened: awake 0.0% of
  the time, with every group well and no reason told.
- **Why nobody saw it:** the fake game's tree had three groups; the list of flags had grown from 145 to 192; and the rounds in the real game read with 8,192 copies, through the probe and not through the shell. Each
  part had passed.
- **The mend (Engine's, on wip/start):** 4,096 copies and 1 MiB for the reader on its own thread, and a flag frame that gives itself up when little is left. In the rig, 1,024, 2,048 and 4,096 copies all end awake
  as they should.
- **The most a reading takes, everything at the game's size:** 1,358 copies and 101 KiB, measured with the tree, 48 characters, every known place within reach and 16 texts asked. With what the rig leaves out about
  1,550, and with the deepest tree there can be about 2,300 (both reckoned). By the fifth round's times, 0.2 to 0.3 ms.
- **A second way into it:** the place look-up asks up to 18 flags. With 512 copies and many known places near, it ran out, had no answer, and asked again at once: every reading was dropped. It should look at what is
  left before each flag, as the flag frame does now.
- **What a rig needs, besides being right:** the game's sizes. The ones known: 11,928 flag groups; 125 characters in the near list, of which 48 are walked; 7,045 rows of characters; 472 and 422 rows of places; six
  places for players. The seam test now runs with the shipped content and a tree of that size, and asks that the most a reading takes is no more than half of what it may.
- **A trap in the rig:** the core gives out its list of flags in its first step, which is a lifecycle message. The rig passed on what the core wants only from snapshots, so the reader had no list, and the case
  passed at first without the mend.
- **The rest of the way from start to awake** was held against the rounds' records and agrees: the known flag, the screen's numbers, the players' list, the journey, the clock, the camera, the classes, the texts' and
  the number tables' forms.

### y1.93 A flag's node in the game's tree is remembered, and a tree made anew is noticed within a frame or a round of frames

`2026-12-24` · FACT (on the fake game, at the game's sizes), METHOD · `#devkit` `#lodestar` · refs: y1.92; ARCH§6.9; K686; QY128; test/start-read

- **What it saves:** a watched group cost the way from the tree's root, some fourteen copies; now its own node and its block. A flag frame of 34 groups goes from about 500 copies to about 80, and a place look-up of
  18 flags from up to 259 to 37. The dearest reading, everything at the game's size, goes from 1,358 to 862 copies: the first one after a load, when nothing is remembered yet.
- **Why a remembered node may be believed:** it is read each time, and has to hold its group's number still. All is forgotten when the flags' object, the tree's head, root or number of groups changes, and in each
  new world until the known flag has read right. What no such sign shows (a node replaced deep in the tree while the old one still stands in memory, unchanged) is found by looking for one group a frame from the
  root, each in its turn: with 34 groups that takes at most some 14 seconds at ten readings a second. The frame that finds it is not told, so no frame mixes old and new.
- **Not known:** whether the game ever does the last. In the rounds the tree's records stood still while a world was loaded; the turns are there because nothing would say so if it did.
- **What can wait looks at what is left:** the place look-up before each flag, each text and each row asked for. With too little left it waits for the next reading, and a place that was found stands meanwhile. With
  any budget from 420 copies up, in a crowd, no reading is lost to them.
- **Two faults that the tests let through at first,** of eleven put in on purpose: a tree as flat as the rig's makes the first look for a place cheaper than what is kept back, and with it the check before each flag
  looked needless. The game's tree may be twice as deep. So the rig's tree can lean now, and a budget is tried in steps finer than what the fault would cost.

### y1.94 Roderika's first name number is hers after all, and what sends her to the hold; D's two places on the road; Seluvis's puppets

`2026-12-24` · FACT (en-0101, en-0076, en-0081, en-0082, en-0085; game 2.7.2.0), LIKELY or SPECULATION where it says so · `#devkit` `#datapiler` `#roster` `#talk` `#quests` · refs: DP38, DP47, DP50, DP53, DP54; y1.23; y1.65; y1.69; y1.84; 0013§17

- **132000 is Roderika's.** The name holds `heartbroken` and `maiden`. y1.23 dropped it, wrongly: five words that the name doesn't hold say nothing of whose it is. Of its two rows, 523200010 stands at the
  shack (map 60413800, body 1041380720), and 523200000 stands nowhere. Before a name is dropped, the words its owner is known by in our own notes come first.
- **At the shack** she stands while 3705 is set. She is gone once 3703 is set and neither 3700 nor 3701 is.
- **Her steps,** all in event 3719 and all needing 3700: 3705 to 3707 by 1041389413, which her own talk sets, or by 3062 from any stage; 3707 to 3708 by 11109213; 3709 by 110 from any stage. 3704 and 3706 are only ever
  cleared. 11109279 is set by her talk in 3709 alone. So in 3709 she is at the third place (11100712) until that
  talk, and back at the second (11100711) once it is had.
- **D on the road:** body 1044390700 stands while 4045 is set and 1045390700 while 4046 is. 4046 waits for 1045390800, the fall of `drowned_mariner`. So the first meeting can be at either. 1045399206 closes his first talk at the
  second place, and LIKELY 1044399206 does at the first.
- **How "-1" reads:** in the tables of DP50, DP52 and DP53 it says that more than eight flags are asked, so none is told. It never says that nothing is asked. What sets 3705 and 4045 is such a step, so that the two begin there is
  LIKELY only.
- **A body near is no proof that it is shown** (Lodestar, from the tapes of rounds 38 to 47): rows 523200179 and 523200279 were both near in the same two runs. The scripts switch off what is placed all the same. The core counts
  somebody as there only once they have been drawn or the like (`identity/there.cpp`).
- **`seluvis.cellar_owned`, nearer but open.** 1034502726 is set by event 1034500719 of map 60345000, which looks at six flags ten apart, 120790 to 120840. SPECULATION: what a shop has sold, one for each puppet. Then
  1034509338, which follows it, tells that a puppet was taken, and his owning the cellar is 1034509328 or 1034509329, before it. No lot on the maps carries 400146, so it is no find. The shop's rows with those six flags and with
  400146 would settle both. It goes with the next run that is needed anyway.
- **Two falls more for Lore's library** (en-0067, FACT for the scripts): 1042360800 and 1034450800 each set the flag of their own body's number and no other. The first is `boss.road_sentinel` in Lore's catalogue, and stands in
  great-fights.json as the 72nd fight. Its bar's name, 903251600, was never asked, so who it is rests on its place.
- **Later (2026-12-24, y1.95):** the last bullet's end is wrong. The name was asked, in en-0065: it holds `tree` and
  `sentinel` (question 12, bar-name-check.json). So who it is is FACT.
- **Later (2026-12-24, Lodestar 22):** seen in play, once each. 1044399206 is set at the end of D's first talk on the road, so that is FACT. In the hold she stood as 11100711 with 3708 set, and as 11100712 with 3709 set.

### y1.95 Who carries a name, can talk, and is unknown to EldenNet: the merchants' range was a guess, and four helpers' rows were left out

`2026-12-24` · FACT for the numbers (en-0013, en-0014, en-0054; game 2.7.2.0) and for the code read (wip/b23 a12795cc), LIKELY or SPECULATION where it says so · `#devkit` `#datapiler` `#roster` · refs: O45, O59, NPC §1.3, NPC §1.4, y1.31, y1.94

- **What was held against what:** the census's 699 rows (213 names) against the rows that personas.toml and characters.toml bind. Of the base game's, 124 rows are bound to nobody, 86 of them stand on a map, and 45 of
  those have a talk number.
- **The travelling merchants are never matched.** speech.toml and types.toml give them the range 528010000 to 528019999, worked out from a row's shape and marked unverified. The game has no named row in it. Talk code 801 is
  on 18 names, 180101 to 180119 without 180114, with 19 rows from 32001110 to 32003010 and 21 places, all of model 3200, all with a talk number. The range [32001100, 32003099] holds these 19 and no other row that has a
  name or a talk number. The one beside them, 32001010, is `kale`'s.
- **What follows in the code:** a merchant resolves to nothing. The type "Travelling merchant" on the settings page rules nobody, and a generic line may be said within 15 metres of one, where DESIGN §8.7 wants it held
  until S3 can tell. The talk key still answers, once the name is read (rule (e)).
- **The finger readers but Enia** have no entry either: 9 names, 175000 to 175008, on 10 rows from 21600000 to 21601066. Seven of the rows stand at 8 places, all of model 2160 and with talk code 101. LIKELY they want what the
  merchants have; [21600000, 21601099] holds them and nobody else.
- **Four rows of people EldenNet knows, under a second name number that nobody asked about:** 533160124 (131601, in the academy), 533310026 (133101, in the precipice), 533340020 (133401, in the albinaurics' village) and
  533340070 (133402, in the ruined capital). All four have team 2, a helper's, and no talk number. By the rows' digits they are LIKELY `sellen`, `boggart` and twice `nepheli_loux`.
- **The rest is as Lore's roster has it:** copies, puppets, stand-ins, corpses and things with a voice.
- **What the scripts can tell instead of a look in play:** six second bodies wait in rows.md for someone to see whether they are alive (`iji`, `seluvis`, `d`, `pidia`, `irina`, `thops`). They were not in en-0076, which took
  bound rows alone. The flags asked before each is switched on would tell. en-0102 asks that, with the names above and what sets 3062; it is checked and waits for the next run that is needed anyway.

### y1.96 What 3062 LIKELY is: the mark that the Tarnished has reached the lake country, one of a row of such marks

`2026-12-24` · FACT for what the scripts ask (en-0082, en-0083, en-0090, en-0101; game 2.7.2.0), LIKELY or SPECULATION where it says so · `#devkit` `#datapiler` `#quests` `#world` · refs: DP52, DP53, DP56, y1.58, y1.94, y1.95; Engine's K708

- **Who asks it:** `ranni` leaves the church (3747) by 3062, by 1034509419 at the three towers, or by either of two flags of the church's own. `hyetta` begins (3386) by 3062, by `boss.godrick`'s 9101, by Edgar's 3403 or by
  1043319206. `roderika` is at the hold (3707) by 3062 or by her own talk. All three fit one thing: the Tarnished has gone on from Limgrave to the lakes. LIKELY; no script that sets it has been read.
- **It has neighbours.** The talk at the graces asks 3062, 3063, 3064 and 3065 one after another. `d` is at the hold (4047) by 132 (the academy reached), 3063, 3064 or 1051439205: each a place further on. Roderika's talk, the talk
  of block 351 and that of the jars' village (226) ask 3063 alone.
- **What it may give:** SPECULATION: 3063 is `reached.altus`, which has no number yet. en-0102 now asks what sets or clears 3060 to 3069, in the event scripts and in the talks: the map of such a step would tell the place.

### y1.97 Nobody who can be spoken to is refused by the region: the open country's rule holds against the game's own places

`2026-12-24` · FACT for the places and the numbers (en-0050, en-0063, en-0075, en-0076; game 2.7.2.0) and for the content read (feat/lore d9736851), LIKELY where it says so; nothing here was seen in play · `#devkit` `#datapiler` `#map` `#quests` · refs: O219, WHY§1648, y1.51, y1.95; Lore's tracks.md §32

- **What was asked:** a character whose stage stands in another region than the Tarnished's is held as away and stays silent. In the open country the region is the nearest site of grace's. Lore's sweep of 2026-12-23 was made
  before that was read. So each place where a bound person stands was held against regions.toml and against the ground of their stages, a stage without `at` keeping the last one's.
- **How it was reckoned:** a grace is known only by its square of the map, so for each place all the regions were taken that the nearest grace could have. 62 of the 106 places in the open have one such region, 36 have two and 8 have
  three. Each has to fit.
- **It fits.** Every body that a step puts in a place (flags/bodies.toml, 49 of them) stands where its stage says, or in a region beside it. The one exception is meant: the prisoner in his cell, whose stage refuses talk.
- **Three people have a body with a talk number that no stage of theirs reaches:** `bernahl` in the capital and in the falling city, and the prisoner in his cell and at the moat. Those are the fights and the cell that Lore has settled
  so. The third is `yura` at the Hold, 11100730: its one switch in the scripts puts it away at the map's start and asks nothing, so LIKELY it is never seen.
- **Close, and not neighbours in regions.toml:** `gelmir` and `liurnia`, whose graces lie within three squares of each other 47 times. No stage of anyone's meets that border today. A new one would have to name it.
- **One number asked in the wrong way.** `nepheli.lord` (4229) lies in the range that her block's event takes back at each change of stage (y1.62 has the ranges). as_found.toml asks it twice as `!flag(…)`; everything else asks
  `passed(…)`. Once it is taken back, one line would have her gone on and another would have her as the castle's lord. Two more stage numbers are asked with `flag(…)`, `enia.refused` (3487)
  and `ranni.asleep` (3748), and rightly: both say what holds at the moment.

### y1.98 The merchants, three helpers and five second bodies are settled, 3062 comes from the common script, and two cards' ranges hold other bodies too

`2026-12-24` · FACT for the numbers and the names' words (en-0102; game 2.7.2.0, read anew after the owner installed the game again), LIKELY or SPECULATION where it says so; nothing here was seen in play · `#devkit` `#datapiler` `#quests` `#roster` · refs: DP8, DP38, DP50, DP52, DP53, O45, O59, y1.69, y1.95, y1.96; Engine Support's ESQ17

- **Merchants:** all 18 names, 180101 to 180119 without 180114, hold `merchant`. So the range [32001100, 32003099] of y1.95 is theirs by the game's own text.
- **Finger readers:** 175001 and 175003 to 175006 hold `finger` and `reader`. 175007 and 175008 don't, on rows 21601050 and 21601066: the same model and talk code, under another word.
- **Helpers:** 131601 holds `sellen`, 133401 and 133402 hold `nepheli`. So 533160124 is `sellen`'s, 533340020 and 533340070 are `nepheli_loux`'s. 133101 doesn't hold `boggart`, so 533310026 stays open.
- **When a helper stands there:** all four are put away at the map's start and brought out by the common event 90005781, once a number of the map's own is set and while a great foe hasn't fallen: `sellen` with 14000850, the academy's wolf;
  533310026 with 39200800, the cliff's wyrm; `nepheli_loux` with 1035420800, the cleaver in the village, and with 11050800, the first lord.
- **Second bodies,** the question that rows.md leaves for someone to look at. The scripts bring each out in one stage alone:

| Row | Body | Out while | What it LIKELY is |
|---|---|---|---|
| 46040120 | 1034500720 | 3766, `ranni`'s service | `iji` alive: his sending in the tower, with a talk number |
| 523070220 | 1034500703 | 3569, Seluvis's death | `seluvis` dead |
| 36709920 | 1035500701 | 3569 | `pidia` dead |
| 523190179 | 11100736 | 4048, D's death, until 400349 is set | `d` dead, until what lies on him is taken |
| 523330024 | 14000740 | 3806, after the key | `thops` in the academy, dead |
| 523100112 | 1045340701 | more than eight flags, so none is told | `irina`: open; she stands a metre from the first |

- **3062** is set by event 3043 of the script that every map shares, one of five of one form: 3042 to 3046, for 3061 to 3065. Each asks more than eight flags, so none is told, and no talk sets any. 3060 and 3066 to 3069 are set by no script.
  Five marks of one form fit five lands, and the flags may be the lands' sites of grace (SPECULATION). A job that names those sites' flags would tell, within DP53. Until then 3062 stays LIKELY the lake country, and 3063 as `reached.altus` SPECULATION.
- **The six cards' ranges.** The third and fourth counts are of pairs of a row and a model, each once, so a row that stands with two models counts twice:

| Card | Range | Rows | With a name number | Pairs placed | Of those with another model |
|---|---|---|---|---|---|
| godrick_soldier, 4311 | 43110000 to 43119999 | 46 | 0 | 24 | **4** |
| kaiden_sellsword, 4050 | 40500000 to 40509999 | 8 | 0 | 4 | 0 |
| demi_human, 4100 | 41000000 to 41099999 | 47 | 0 | 35 | **6** |
| raya_lucaria_soldier, 4312 | 43120000 to 43129999 | 27 | 0 | 17 | 0 |
| leyndell_soldier, 4313 | 43130000 to 43139999 | 52 | 0 | 30 | 0 |
| vulgar_militia, 4321 | 43210000 to 43219999 | 32 | 0 | 22 | 0 |

- **What follows for the cards:** four ranges are clean where a map places a body. Two are not, and counts can't say which rows. A card's match takes a row, a range or a model, any one of them (who.cpp), so a range can't be narrowed by a model there.
  A match by the model alone would leave the odd ones out, but may take in rows outside the range, which nobody has counted.

### y1.99 The demi-humans' card has a range ten times as wide as every other card's, so its six odd pairs LIKELY belong to the next models' rows

`2026-12-24` · LIKELY; the count is in job en-0103, which waits for the next run that is needed anyway · `#devkit` `#datapiler` `#roster` · refs: y1.98, ER04 §2.7, DP8, DP40, DP53; Engine's K721, Engine Support's ESQ18

- **The width.** Five of the six cards take the ten thousand rows that begin with their model's number. demi_human takes a hundred thousand, 41000000 to 41099999: the rows of the models 4100 to 4109.
- **Why that matters.** On the maps, 32,391 of 32,464 characters with a model stand with a row that begins with their model's number (en-0102's log). So a body with another model than 4100 in that range LIKELY has a row of its own model, as 4101.
- **What follows.** 41000000 to 41009999 is the range of the one model. en-0103 counts the pairs in it, how many of those have another model, and what stands in the rest. This doesn't touch 4311's four pairs: they stand within the narrow range.
- **The six rows' numbers can't be given.** A share file may hold rows that a job picks by name or by an explicit list of ids (DP8), and a list of every number that a range could use isn't one (DP40's option (b)). It would take the owner's yes and a new step in DataPiler, and with a clean count nobody needs it.
- **Settled for 4311** (ESQ18): its card is matched by the eight rows met in play, and grows with each round.
  *Later (2026-12-24):* counted: 29 pairs, all of model 4100, and the six others all of 4101 (y1.112).

### y1.100 Iji is silent in the shipped content, taken for a troll; and 4717 is a step of Kalé's at which he is there

`2026-12-24` · FACT for what the engine does (wip/start 17a2a855, whose content is wip/b23's) and for what the scripts ask (en-0070, en-0076, en-0083, en-0084); LIKELY and SPECULATION where it says so · `#devkit` `#roster` `#quests` · refs: y1.62, y1.99, DESIGN §7.5, NPC §1.3, O63, O242, ER07 §4.2; Engine's K722

**Who `identity/speech.toml` silences.** Every bound row of the shipped content, 417, went through the engine's own resolution. 22 of them bind only from a later stage and were
read by their number instead: none lies in a silent range. What came out:

- **`iji`, all three rows** (46040000, 46040020, 46040220): perceived as "a troll", never speaks, never remembers. The entry for the trolls takes 46000000 to 46099999, the rows of ten models, and his model is 4604. An entry holds for a bound person too, unless one names them (DESIGN §7.5), and none names him.
- **`melina`, row 21800000 alone:** not perceived, not speaking. That entry is older than O63 and O242, which let her talk. Her four other rows speak, and so does she with no body at a grace. No map places this row. But a body of hers on it would keep the one without a body away (`place_companions`), and she'd be mute while it stands.
- **The others who don't speak** are nine whose own files say so: `azur`, `ensha`, `garris`, `goldmask`, `lusat`, `phillia`, `tanith_knight`, `therolina`, `twin_maidens`, and nobody by mistake.
- **The mend, tried:** an entry `match = { persona = "iji" }` with all three set to true. He then speaks and remembers, and the trolls stay as they are. A test that walks through every bound row would catch the next one.

**4717, offset 17 of Kalé's block:**

- **Who sets it:** event 4719 of the script that every map shares, and no script of a map. The same event takes it back, along with the other steps of his block, so LIKELY only one of them stands at a time (y1.62). His own talk (block 800) asks it once and never sets or clears it. Other talks weren't asked.
- **What hangs on it:** his body at the church is out while 4705 or 4717 stands, and put away while neither does. And event 4719 sets 4705 once 4700 and 4717 both stand.
- **What it LIKELY is:** a step before his usual one, at which he is there, and which ends by itself. The label that others give it, asleep in the church, fits that. "Away" doesn't: he is away when neither stands.
- **Open:** what event 4719 checks before it sets 4717. en-0103 asks that now, and whether another talk sets it.
  *Later (2026-12-24):* 4717 comes from 4705 once 1042369414 is set, and no talk sets it (y1.112).

### y1.101 Two people fall back to an earlier stage at a step that nothing names: Patches would be silent, and Tanith in the wrong room

`2026-12-24` · FACT for the scripts (en-0050, en-0076, en-0082, en-0084) and for what the engine does with the content (run on wip/start 17a2a855, whose stages for the two are feat/lore d9736851's), LIKELY where it says so; nothing here was seen in play · `#devkit` `#quests` · refs: y1.62, y1.97, ER04 §4.4, ER07 §4.4, MEM §12.4, B59

- **What was asked:** 134 step numbers bring a body out, and 68 of them have no alias in the catalogue. A stage read with `passed(…)` holds through such a step. One read with `flag(…)` ends as the game takes its number back,
  and the person falls to an earlier stage. All 68 were held against the stages of their people. Two go wrong.
- **`patches`, 3694** (offset 14). His last cave brings the same body out, 523090310 on `m31_00`, for 3692 and for 3694. His stage `last_shop` reads 3691 or 3692 alone. At 3694, the contract taken, the engine gives `manor_gift`,
  whose ground is `volcano_manor`: in his cave he counts as away and stays silent. Without the contract he falls to `cave`, which is the right ground.
- **`tanith`, 3110 and 3111** (offsets 10 and 11). Her second body, 523000138, is out at 3109, 3110 and 3111 alike. `at_the_body` reads 3109 alone, so at the two later ones she is back in `lord_fallen`, "in the great hall", and
  may talk of leaving the house. The manor's track loses its `vigil` in the same way.
- **The mend, tried:** a third alias in `last_shop`'s `when` for 3694, and `passed('tanith.devouring')` in both places in place of `flag(…)`. Both people then keep the right stage at every one of these steps.
- **`tanith.hosting` can have its numbers.** ER04 §4.4 left open which of two label sets the game reads. The scripts settle it: her body in the hall, 523000038, is out at 3105 to 3108 and at no other step, and the one far below, at
  her lord's side, at 3109 to 3111. So she hosts while any of 3105 to 3108 stands: 3105 first, 3106 from the first letter (400073), 3108 from her talk after her lord's fall (16009208 with 16000800).
- **Open:** what 3107 and 3694 wait for, and what sets 16009265, which 3110 waits for. en-0103 asks it, beside Kalé's whole block.
  *Later (2026-12-24):* 3694 comes right after the second fight in the cave, before 3692; what 3107 waits for isn't a flag; 16009265 is read (y1.112).

### y1.102 The steps are held to their grounds by a test, for every quest person

`2026-12-24` · METHOD; FACT for what the test finds; the grounds themselves are leads read in the scripts and the maps, none seen in play · `#devkit` `#quests` · refs: y1.97, y1.101, DP50, O219; Engine's K729

- **What it is:** `test_step_grounds.cpp` in en-core's tests, with a table of its own, `tests/knowledge/step_grounds.toml`: 41 people, and for each the steps of their block in the order of the story, with our key for the ground. No row, no body and no map.
- **What it asks of each step:** set alone, with everything the stages before it ask, the person stands on that ground or beside it, and isn't back in an earlier stage. A step that a stage names and the table lacks is a fault too, so a new persona brings its lines along.
- **What it found** on the content as it was: the faults of y1.101 and no other. With the mends of y1.101 in a copy it passes.
- **One thing it makes plain:** `ranni` in her tower (3747) counts as away until 1034509405, 1034509410 or 1034509411 is set. That is LIKELY as it should be. The game's own first talk there sets one of them, and she gives her name in it.
- **What it doesn't see:** a body that stands in two places at one step, where a flag of the person's own decides (`sellen`, 3466 and 3467), and any step that no script switches a body for and no stage names.
- *Later (2026-12-24, Engine's K732, DECIDED):* DP50 lets EldenNet commit the numbers it uses, and 71 of the 160 steps had no alias then (67 since Lore's mends) and are read by nothing. So the table holds no number at all: a step stands there by its alias, or as a place in the order with its ground alone. That asks the same, since a number without an alias changes nothing when it is set. One of several unnamed steps running, with the same ground, is enough, which leaves 135 places, 93 of them by an alias. On Lore's mends (feat/lore 007e81e9) every step passes, so no unnamed step needs an alias of its own.

### y1.103 Whom the player can call to a fight: Lore's fifteen are on the game's maps, 20 of their 24 rows are bound already, and none as a helper

`2026-12-24` · FACT for the rows, the maps and what the scripts switch (en-0013, en-0014, en-0076, en-0102; game 2.7.2.0) and for the code read (wip/b24 2d7b0afb and before), LIKELY or SPECULATION where it says so; nothing here was seen in play · `#devkit` `#datapiler` `#roster` · refs: O42, O85, NPC §1.3, DESIGN §7.6, y1.95, y1.98; Lore's sheet B88; Engine's K736

- **How a helper's body is told:** its row has team 2, it is put away at the map's start, and the common event 90005781 brings it out while the fight's own fall is unset. On the festival's ground an event of that map does the same. So the
  script itself says which fight a body belongs to.

| Who | Row, and the fight by our own ids | Bound |
|---|---|---|
| `rogier` | 533250014 `margit` | yes |
| `nepheli_loux` | 533340014 `godrick` · 533340020 `foe:cleaver_one` · 533340070 `foe:first_lord` | the first |
| `d` | 533190020 `foe:drowned_mariner` · 533190120 `foe:catacomb_assassin` | yes |
| `sellen` | 533160124 `foe:academy_wolf` | no |
| `blaidd` | 20109310 `foe:gaol_prisoner` · 20109140 `radahn` | yes |
| `alexander` | 44909040 `radahn` · 44909850 `fire_giant` | yes |
| `patches` | 533090040 `radahn` | yes |
| `melina` | 21801034 `morgott` | yes |
| `yura` | 533181110 `agheel` | yes |
| `edgar` | 533110012 `foe:headland_beast` | yes |
| `boggart` | 533310026 `makar` | no; LIKELY his |
| `millicent` | 533481026 `makar` · 533481030 `foe:windmill_one` · 533481033 `foe:gate_sentinel` · 533481050 one on the mountaintops that no list of ours has | yes |
| `jerren` | 533121040 `radahn` | yes |
| `bernahl` | 533260072 `foe:hooded_pair`, two bodies | yes |
| `dung_eater` | 533230035 `foe:sewer_omen` · 533230034 `morgott` | yes |

- **Against the wiki's list (B88):** every fight in it is borne out but one: `sellen`'s wolf is the academy's and not the capital's. `millicent` has a fourth. The library's fight between `sellen` and `jerren` is another thing: their bodies there, 533160024 and
  533120024, are bound and have a talk number, and no script read switches them.
- **Two more personas answer a call:** `devin`, 533190065, against `foe:falls_gargoyles`, and `shabriri`, 533181070, against `foe:first_lord`. Both rows are bound. Of the characters, `tragoth` (three fights), `istvan`, `okina`, `therolina` and `polyanna` do.
- **Three rows want nothing but their binding:** 533160124, 533340020 and 533340070, whose names en-0102 settled.
- **`boggart`'s was asked with the wrong word.** 133101 doesn't hold `boggart`, which y1.98 took as leaving it open. But his own number, 133100, doesn't hold it either (en-0047); it holds `blackguard` (en-0048). en-0103 now asks 133101 for that word.
- **No row in the content has the form `summon`.** All are bound as `default`, where NPC §1.3 wants `form = "summon"` or `chr_type` 19. So it rests on the live `chr_type` alone that a called helper keeps to fight lines, holds no conversation and isn't
  taken for the person at home. That value in our builds is still S1's to measure. If a called body has another one, the talk key could open a talk with `rogier` on the way to `margit`, as if he were at home in the castle.
- **What the form can be set on:** a row that stands nowhere else. That holds for all of the table but five: 20109140, 44909040, 533121040 and 533090040 also stand on the festival's ground by themselves, the first three with a talk number of their own there,
  and 533481030 has a second place that no script read switches. Those five have to wait for the live value.
- **The stage doesn't hold a fight line.** The region's rule (O219) holds conversations and a person's own calm lines, and a fight's line is asked neither (gates.cpp). So `rogier` may speak against `margit` though his first stage stands in the castle.
  Only a stage with `chat = "mute"` silences those too, and of these people `sellen` alone has any: `stone_given` and `ruined`.

### y1.104 Three people whose body lies there after their death stand at a stage that talks, and nothing EldenNet reads would tell

`2026-12-24` · FACT for what the scripts switch (en-0076, en-0083, en-0084; game 2.7.2.0), for the code and content read (wip/b24 2d7b0afb, feat/lore eb06a384) and for WHY§1266's body; LIKELY that these three bodies are of its kind; none of
the three was seen in play · `#devkit` `#datapiler` `#roster` · refs: WHY§1266, NPC §3.2, §5.3, y1.98; K737; Lore's tracks §20, rows.md

- **Asked:** which bodies the scripts bring out while their person's own death number (+3 of the block) is set, and what EldenNet then holds them for. 227 bodies of ours are brought out by scripts; six of them with that number set. For ten bodies every
  way in asks more than eight unnamed numbers, and of those this says nothing.

| Who | Body, and when it is out though +3 is set | The stage there | Held back? |
|---|---|---|---|
| `diallos` | 523140220 in the jars' village: 3451 and 3443, until 1039449316 | `dying` | **no** |
| `rya` | 39509138 in the manor: 3429 and 3423. No script read brings it out otherwise | `asks_death` | **no** |
| `dung_eater` | 523230135 in the gaol: 4243 and 35009323 | `asks_curses` | **no** |
| `boc` | 523420024 in the library: 3948 and 3943 | `reborn` | yes, `refuse` |
| `boggart` | 523310033 at the moat: 4147 and 4143 | `dying` | yes, `refuse` |
| `patches` | 523090310 in his first cave: 3683 with 3691 and 31000850 | `last_shop` | no, and LIKELY rightly: he keeps shop there again |

- **The live reading doesn't hold them.** backend.cpp takes someone for dead with life at 0 and the dead bit, both. WHY§1266 measured one body that a quest left: full health, the dead bit clear. If these three are of that kind, the talk key opens
  a talk with the dead `diallos`, and he may greet the Tarnished as a friend, from his stage's own seeds. rows.md calls a corpse that answers the worst mistake of all.
- **NPC §5.3 has a second guard, which isn't built:** the block's +1, +2 and +3 bits (gating.cpp: "wait for the catalogue"). NPC §3.2 leans on it where it says that no persona needs a "dead" stage.
- **`patches` is why that guard can't be one rule for all.** His +3 is set on the way to his last cave. A rule that reads +3 as dead for good would silence him in his shop.
- **The small mend, in content alone.** `rya`: take the binding of 39509138 out, since the body is only ever a dead one; the other three of 131310 stay. `diallos` and `dung_eater` have one row alive and dead, so each wants a last stage with
  `chat = "refuse"` and `state = "senseless"`: `passed('jar_bairn.after_raid') && passed('diallos.dying')`, and +3 of the prisoner's block, 4243, which has no alias yet.
- **Such a stage needs a `road` of its own,** as `rya`'s `asleep` has. One that only restricts holds while its numbers can't be read (NPC §3.2), so without a road the two would be silent alive, too, until the flags are read.
- **The six second bodies of y1.98 stay unbound,** and rightly but for `iji`'s sending, which is alive. With WHY§1266 and the numbers there, Lore's bodies found (tracks §20) have what they waited for: each is a character with a row of its own, and one
  number brings it out.
- **Tried** in a copy of feat/lore eb06a384 with GCC, nothing of it committed: the binding out, the two stages in, the new alias in the catalogue and, with an invented number, in the tests' own copy of it (pilot-overrides). The content loads and en-core's
  suite passes but for test_content.cpp:271, which lists `diallos`' stages by name and wants the new one. The step-grounds test (y1.102) passes on eb06a384 as it stands.

### y1.105 No other bound row is a dead body's alone, by the scripts; one of `rya`'s may also lie there dead

`2026-12-24` · FACT for what the scripts switch (en-0076, en-0102; game 2.7.2.0), LIKELY or SPECULATION where it says so; nothing here was seen in play · `#devkit` `#datapiler` `#roster` · refs: K742, y1.104, WHY§1266, Lore's tracks §22

- **Asked (K742):** which other named people have a body that only a script of their death brings out, on a row that no living body of theirs uses. Read over the 213 bound rows that a script brings out: none but 39509138, wherever the scripts tell their
  conditions. A row that stands on a map and that no script switches is not covered.
- **Seven rows stay open,** since each way in asks more than eight unnamed numbers: `gowry` 523490040 and 523490140, `rya` 39509038, `bernahl` 523260010, `boc` 41109020, `goldmask` 36660030, `jar_bairn` 44919020. Two more, `hewg` 34510179 and `jar_bairn` 44919320, are open the
  same way. `hewg`'s is put away once his death number is set, so it is no dead man's.
- **`rya` 39509038, her true shape in the first room,** is LIKELY alive there, as Lore has it. But her other body in that room is put away by the script once her death number is set, and this one isn't. In the second room the very same exchange brings out
  39509138. So if she is killed in the first room, 39509038 may lie there dead (SPECULATION), at whatever stage she had reached.
- **A cheap guard for that:** a last stage for `rya` on `passed('tanith.daughter_dead')` alone, of the kind y1.104 has for the other two. No living body of hers is brought out with that number set, wherever the scripts tell.
- **`goldmask` 36660070,** in the ashen capital, is LIKELY always dead: Lore's tracks have him found dead there. His profile is silent, so nothing can go wrong, and it can stay.

### y1.106 Nobody EldenNet should talk with starts out on an enemy's side; the soldiers' sides are asked in en-0103

`2026-12-24` · FACT for the rows (leads/named-census.json, en-0014; game 2.7.2.0), LIKELY for play, since the game can change a side while it runs · `#devkit` `#datapiler` `#roster` · refs: DESIGN §5.3, WHY§57, DP8

- **Why it matters.** EldenNet takes a character whose live team is 6, 7, 27 or 29 for hostile, and then refuses a talk. A person who stands on such a team at peace would never answer. The live team starts LIKELY from the row's own.
- **Read:** every bound row of the personas and of the character index that is placed on a map, against its row's team, on feat/lore 6a8d6208.
- **Personas:** of the placed rows whose form is "default", two start on a hostile team, and both are meant to: `blaidd` 20109120, whom the scripts bring out at `blaidd.mad`, and `millicent` 543480040, a body with no talk of its own. The five
  that have a talk and the form "invader" are on 27, as they should be.
- **Character index:** 28 placed "default" rows start on 6 or 27, and none of them has a talk of the game's. Those with a talk are on 0 or 26. Nothing to mend.
- **The other way round is open:** whether a soldier stands on a team that EldenNet does not take for hostile. He would then stay out of the fights' lines. WHY§11 has the unnamed rows on 35 teams, and the set names four. en-0103, not yet sent,
  now also counts the unnamed rows by team, the rows of the six cards by team, and for five cards the kinds of bodies placed and how many of them have another model than the card's. Counts alone, under DP8.
  *Later (2026-12-24):* 60 of the six cards' 205 rows are on team 48, which isn't in the hostile set (y1.112).

### y1.107 A great foe that speaks has a talk number of its own, and those that don't speak have none

`2026-12-24` · FACT for the numbers (named-census.json, unnamed-speakers.json, boss-leads.json, great-fights.json; game 2.7.2.0), LIKELY for what follows from them; nothing here was seen in play · `#devkit` `#datapiler` `#bosses` `#talk` · refs: K751, O217, ER03 §6, WHY§1457, y1.33, y1.56, y1.103; Lore's tracks §25

- **Asked (K751):** how a great foe's shout in a fight is started, whether a helper without a talk number can speak, and which holders of a bar have neither a talk number nor an event that makes them speak.
- **The 72 fights.** Thirteen of the bars' bodies have a talk number, ten foes in all:

| Foe | Row | Talk |
|---|---|---|
| `godrick` | 47500014 | 207101000 |
| `margit` | 21300014 | 204101000 |
| `morgott` | 21300534 | 204111100 |
| `godfrey` | 47210070, and his second body 47200070 | 206101105 |
| `foe:gideon` | 523240070 | 324001105 |
| `mohg` | 48000068 | 209101205 |
| `maliketh` | 21100072 · 21101072 | 202111300 · 202101300 |
| `rennala` | 20300024 · 20310024 | 200101400 · 200111400 |
| `malenia` | 21200056 | 203101500 |
| `rykard` | 47100038 · 47101038 | 214101600, on both |

- **It agrees with a list made another way.** Lore sorted the bosses by the research's voice actors and lines (O217). Of the 47 foes of these fights that have a profile, 44 agree outright: 9 voiced by Lore have a talk number, 35 silent ones have none. The three others
  have their reason. `lionel` may speak lines of ours, but his file calls him wordless in the game, and he has no number. `vyke` has two forms: the invader has a number, the holder of a bar has none, as Lore has it. `god_serpent` is silent by Lore, but its body 47100038 carries the
  same talk as `rykard`'s, whose first part it is.
- **So a great foe's shout LIKELY comes from its own talk script,** as ER03 §6 supposed. Where a fight turns and another body comes in, that body has a talk number too: `maliketh` and `rennala` each have two, `rykard` and `godfrey` one on both bodies.
- **What starts it in mid-fight isn't known.** The jobs looked through all talk scripts for the flags they named, and none has told what these ones wait on. Whether they wait on a number that the map's event script sets, or on the foe's health, can't be told from what is here.
- **A voice from another body.** In the queen's fight a plain body, LIKELY unseen, stands at the same spot, 14000760 (row 502010024, model 1000, talk 201901400). It is LIKELY the other speaker of her second part (tracks §25). So a detector there can't go by the bar's holder alone. The maps of
  the first lord, of the capital's king and of the last fight have such bodies too: 11050770, 11000770, 19000700 and 19000710, and the queen's has a second one, 14000750. Who speaks from them isn't known.
- **The helpers.** Of the twenty rows K737 gave the form, three have a talk number, 533340014, 533481026 and 533481050. Of the five others 533481030 has one at both its places. 20109140, 44909040 and 533121040 have one only on the body that stands on the festival's ground by itself,
  not on the one that is called. 533090040 has none.
- **Can a body without a talk number speak?** Not by a script of its own, LIKELY. In play the castle's soldiers bear it out: their rows have no talk number, and in 937 s none had a line, a speaker or a subtitle (rounds 38 to 48). An event script can play a voice's sound on a body (ER03 §6), LIKELY without a subtitle.
  Whether any does so for these isn't known, since the reader has never looked for that instruction. Of animations nothing here says anything.
- **Holders of a bar without a talk number,** 66 rows and two bodies whose row no job told, by our own ids: `foe:gold_warrior` 47200134 · `foe:falls_gargoyles` 47701165, 47700165 · `foe:silver_double` 526100965 · `siluria` no row known, body 12030390 · `lionel` 523610066, 523250066, 523290066 · `fortissax` 45110066 · `astel` 46200062 · `regal_ancestor` 46700065 · `placidusax` 45200072 · `foe:hooded_pair` 35600972 · `foe:academy_wolf` 31811024 · `loretta` 32520054, 32520921 · `foe:temple_one` 35700038 · `elden_beast` 21900078, 22000078 · `foe:catacomb_assassin` 21000820, 21001010, 21000930, 21000830 · `ordovis` 25000933, 25001933 · `tricia` 34600930, 37011930 · `foe:crystal_knight` 42900920 · `margot` 41301932 · `foe:sea_cave_chiefs` 41200910 · `astel_dark` 46200952 · `foe:sewer_omen` 48001935 · `esgar` 523860000 · `makar` 49100026 · `alecto` 21002922 · `bols` 46010920 · `adula` 45021922, 45021920 · `smarag` 45020920 · `foe:cleaver_one` 48200920 · `lansseax` 45102030 · `maggie` 41300032 · `adan` 523560020 · `gilika` 41301030 · `foe:drowned_mariner` no row known, body 1038520340, 49500020, 49500010 · `godefroy` 47500030 · `elemer` 31000931 · `boss:road_sentinel` 32510010 · `foe:windmill_one` 35600030 · `foe:headland_beast` 34600913 · `agheel` 45000010 · `darriwil` 42900010 · `foe:cellar_keeper` 43400910, 43401940, 43400940 · `foe:gate_sentinel` 32500033 · `ekzykes` 45010040 · `oneil` 30500140 · `hugues` 37040940 · `theodorix` 49110052 · `niall` 30500051 · `radahn` 47300040 · `greyll` 45000042 · `fire_giant` 47601050 · `vyke` 523040050 · `borealis` 45030050.
- **What would settle the rest:** the flags of ten of these talks (DP54, allowed), which could go into en-0103; and a count of the event scripts' voice sounds by body, which needs the reader to learn the instruction, a new question to the owner and an update of DataPiler.
  *Later (2026-12-24, K753):* Engine took the first. The ten talks are in en-0103, which goes to the owner with package 60 (`docs/research/eldenring/jobs/en-0103-dp53.json`). The voice sounds wait until play shows a voice without a talk number.
  *Later (2026-12-24):* the ten talks are read (y1.111).

### y1.108 The lines characters say unasked, read and tried on wip/b24: nearly all speak at the right stages, and three things go wrong

`2026-12-24` · FACT for the code at 2d7b0afb (cases on test/unasked 7362cd3f), LIKELY for play · `#engine` `#speech` `#test` · refs: 3cb6251d, c613ef9e, 62f0012e, 09e076f0, 11a9aec0, NPC §5.7, NPC §5.8, NPC §5.9, WHY§853, Lodestar's round 48

- **Read:** the commits that let characters speak first in the real game, and the code around them. **Tried:** each of the 44 characters of personas/ at each of its stages, 245 in all, as shipped and in the game's own realm, 5 m from the Tarnished.
- **What is right.** At 223 of the 245 a greeting is asked for. At 19 the stage holds it, as its file says (asleep, refusing, mad). The other three are the test character without a row and `sellen` at two stages where her usual body is no longer hers.
  For 39 of the 245 the trial's flags alone don't bring the stage meant, since it hangs on a boss or on the world too; there the stage before it was tried.
- **1. A talk of ours ends whenever the partner calls out.** Once S3 has passed, any line of the game's own by the partner ends the talk at once (conversation.cpp:1970), an unasked one too. Round 48 timed two such callers, `boc` as the tree and `alexander` in his hole, with 8 to 20 s between calls.
  Whether they go on with the Tarnished beside them isn't known. If they do, no talk with them outlives the next call, and the reply on its way is cancelled. The same meets whoever opens the box in the first 2 s, before a greeting of the game's own, since the wait of 3 s went.
  While the box is open it holds the keyboard, so nobody has asked for that line. *Tried:* such a line, with no pop-up, talk camera or menu, holds the pages as another's does. One older case then fails, the one that states today's rule (test_states.cpp:527).
- **2. Lines are asked of the model that can never show.** For one who calls again and again a line waits until 25 s of silence, but only at its display (gates.cpp:170). It is still asked for, and the next call drops it. In ten minutes beside such a caller 4 to 6 calls of the model went out, and none showed.
  *Tried:* the same wait at the request.
- **3. With no flag read, 40 characters greet as at their first stage,** however far the journey is. A talk is refused then (NPC §5.7), a greeting isn't. WHY§853 says that a greeting needs no frame, from the days when no flag was verified; now they are. It needs the group of the flags to be off, or its first reading to fail for longer than the gate's 5 s.
  *Tried:* one with a stage that hangs on anything waits for the first frame.
- **Smaller:** a call from 85 m keeps the talk key from somebody at hand (conversation.cpp:552), where NPC §5.8 asks only for no talk within 8 m.
- **The check of the three trials:** GCC, en-core's whole suite: everything passes but the one case named above. The trials aren't pushed, as that code is Engine's. The three cases are, and they fail until it is mended.

### y1.109 The four mends for unasked lines, on test/unasked

`2026-12-24` · FACT for the code and its cases, LIKELY for play · `#engine` `#speech` `#test` · refs: y1.108, NPC §5.7, NPC §5.8, WHY§853

- Engine asked for the trials of y1.108 as a branch, and for the call from far off with them: bab73f9d, on wip/b24 2d7b0afb.
- **The partner calls out while the box is open:** with no pop-up, talk camera or menu, the pages are held and go on 1.5 s after it. A talk that was asked for ends ours as before, and so does a line of theirs when the box is shut, since the game's own key is free then.
- **One who calls again and again:** nothing is asked of the model until they have been silent for 25 s. The wait for the game's first turn holds at the display alone, as before.
- **No flag frame:** one with a stage that hangs on a step says none of their own lines, until the first frame.
- **A call from beyond 8 m keeps the talk key from nobody.** y1.108's own trial put the caller in the snapshot 85 m off, which never happens: the reader lists nobody past 40 m, and 32 at the most (16 while throttled). A mend for listed callers alone would have passed that trial and changed nothing in play.
  So a named speaker whom the snapshot doesn't list counts as far off, unless the list was cut short within 8 m or the characters weren't read this once. A line whose speaker nobody names, one with the talk camera or the pop-up, and any line before S3 has passed keep the key as before.
  *What it risks:* somebody near whom the reader drops for odd values. A talk with another could then open during their line, and its pages would wait for its end.

### y1.110 A line sent while the pages are held ended the talk as idle; and the calling tree does go on calling

`2026-12-24` · FACT for the code and its cases · `#engine` `#speech` `#test` · refs: y1.108, y1.109, Lodestar 23, NPC §5.7, NPC §5.8, S14.1.q

- Lodestar 23 answers y1.108's first question for `boc`: as the tree he goes on calling with the Tarnished beside him (package 59). For `alexander` it stays open. So before the mend of y1.109 no talk with Boc could last.
- **Replayed with his own times against that mend, the talk still ended,** twice in 100 s, as `idle`. Each time the player had sent a line while the pages were held.
- **Why:** the talk's timers stand still during a hold, and all moved on by the whole time held. One that the player's own line had set during the hold landed ahead of the clock, and the unsigned difference to it read as past any limit.
  It met every hold, so a line sent under a banner ended the talk too (conversation.cpp, `hold()`; the same sum stood in `gap_reopen()`).
- **The mend** (ac2b7aad on test/unasked): each timer moves by its own share of the hold. The same replay then ends no talk, and all ten lines of the player's are answered. Two cases stand for it, one by the game's talk and a banner, one with a caller and eight lines sent during his calls.
- **What it teaches:** a mend tried on one call alone passed. The fault showed when the real times were played through, with the player speaking meanwhile.

### y1.111 What ten great foes' talk scripts ask: LIKELY that the fight is on and that it has turned, by two flags with one pattern

`2026-12-24` · FACT for the flags each script holds (en-0103, DP54; game 2.7.2.0), LIKELY for what they mean; nothing here was seen in play · `#devkit` `#datapiler` `#bosses` `#talk` · refs: y1.56, y1.107, ER07 §4.4, K753, Lodestar 24 and 25

- **Asked:** what starts a great foe's shout in mid-fight (y1.107). Ten of the talks with a number of their own were read, step by step.
- **All ten ask the same four flags,** 6000, 6001, 9000 and 3000. So did 20 of the 21 talks read before. They tell nothing of the fight; 9000 is the rest at a grace.
- **All ten ask whether the foe has fallen,** seven by the number of the fight's holder, and `godrick`, `mohg` and `rykard` by the fall's other flag, 9101, 9112 and 9122.
- **"The fight is on" is LIKELY the holder's own number plus 2005.** For `margit`, 10000850, that is 10002855. Nine of the ten ask it. The tenth is the second body of `maliketh` (202101300), which is there only once the fight has turned.
- **"The fight has turned" is LIKELY the holder's number plus 2002,** 10002852 for `margit`. Nine ask it, and that second body asks it in place of the first. `mohg`'s talk doesn't; it has six marks of its own instead, 12052700 to 12052705.
- **Seven have marks of their own, LIKELY so that no speech comes twice.** `margit` asks 10002703 and then sets it, and sets 10002705, which he never asks. ER07 §4.4 has the 27xx numbers of a cave as volatile, so LIKELY they don't outlast a loading screen and have to be watched while the fight runs.
  `maliketh`'s two bodies share one that LIKELY lasts, 13009205, and `mohg` sets such a one too, 12059205. `rennala`'s second body only asks and clears hers, so something else sets them.
- **What no flag tells:** the foe's health, and the Tarnished's death by them. `margit`'s line at that death hangs on something this list doesn't show, LIKELY the script's own look at the player. If 10002852 comes at six tenths of his health, the map's event script sets it.
- **What it may give:** two flags for each great fight, its beginning and its turn, for less than any reading of health. Lodestar watches `margit`'s four in the next fight with him that is needed anyway.
- **What sets them** wasn't asked. That is DP53's question, allowed, and can go with the next job that is needed.
  *Later (2026-12-24):* en-0104 asks it for all 72 fights (y1.114).
- *Later (2026-12-25):* en-0104 has asked it for all 72: 42 have the mark that the fight is on, 27 the one that it has turned (y1.127).

### y1.112 The rest of en-0103: many soldiers' rows are on team 48, which EldenNet doesn't take for hostile; and Kalé is put away for Ranni

`2026-12-24` · FACT for the counts and for what the scripts ask (en-0103; game 2.7.2.0), LIKELY where it says so; nothing here was seen in play · `#devkit` `#datapiler` `#quests` `#roster` · refs: y1.96, y1.98, y1.99, y1.100, y1.101, y1.106, DESIGN §5.3, DP8, DP38, DP53

- **The soldiers' sides (y1.106).** Of the 205 rows of the six cards, 135 are on a team that EldenNet takes for hostile and 60 are on **48**: 27 of 46 for `godrick_soldier`, 13 of 27 for `raya_lucaria_soldier`, 17 of 52 for `leyndell_soldier`, 3 of 40 for `demi_human`, none for the two others.
  Of all 6,325 unnamed rows, 366 are on 48.
  - *Why it matters:* if such a soldier keeps his row's team in play, he isn't hostile to EldenNet, and stays out of the fights' lines.
  - *Not known:* what 48 stands for, how many of these rows are placed, and the live team, which alone counts (DESIGN §5.3). A look at the live teams of a camp's soldiers settles it; S7 is to do that anyway.
- **The demi-humans' card (y1.99):** in 41000000 to 41009999 stand 29 pairs of a row and a model, all of model 4100. The six others are all of model 4101. So the narrower range, which Lore has taken over, is right.
- **`boggart` has a helper's row, 533310026.** His own number, 133100, and this row's, 133101, both hold `blackguard`. The other word asked, for `tragoth`, doesn't fit.
- **`patches`, 3694:** set once 31000850 is, while 31009256 isn't. 31000850 is his second body with a fight in the cave. So 3694 LIKELY comes right after the second fight, when he has begged off, and goes when 31009256 is set, LIKELY by his talk, for the last shop, 3692.
  y1.101's mend holds: 3694 belongs to `last_shop`. It comes before 3692, though, not after it.
- **`tanith`, 3107:** its step asks no flag but 3100, that she is friendly. So what it waits for isn't a flag, and the scripts' flags can't tell it. **3110** waits for 16009265, which event 16003705 sets at 3109 once nobody rests at a grace. So she LIKELY goes on from 3109 by herself, and `passed(…)` for her vigil is right.
- **`kale`:**
  - *4717* comes from 4705 once 1042369414 is set, and goes back to 4705. No talk script sets or clears it.
  - *4718 is set by Ranni's own event 3759,* on the two flags that her stage 3746 waits for, and by two more events at the church while she is there. LIKELY it puts him away for her, as 3758 does with her (y1.80). So he LIKELY isn't at the church while she is.
  - *4706 to 4716 and 4719* are set by no event script. Two events under the capital put him away too, one while 4705, 4708, 4709 and 4710 are clear, the other while 4705 and 4710 are. SPECULATION: they are left from a longer road that the game doesn't walk.
- **3061 to 3065** each ask more than eight flags that the job didn't name, so by DP53's bounds none is told. What the five marks stand for stays LIKELY, as y1.96 has it. None of the 176 flags asked for graces in the open lands is set by an event script, so they LIKELY come from the graces themselves.
  *Later (2026-12-24):* 48 is hostile in play (y1.113).

### y1.113 Team 48 is hostile in play, and EldenNet doesn't see a fight with such a soldier at all

`2026-12-24` · FACT for play (Lodestar 26: rounds 48 and 49, three tapes, the camp and the roads in Limgrave) and for the code at ac2b7aad (tried); LIKELY where it says so · `#engine` `#bosses` `#speech` `#test` · refs: y1.106, y1.112, DESIGN §5.3, NPC §5.2, Lodestar 26

- **In play:** living soldiers of seven rows of the 4311 kinds stood on 48. One of them was the Tarnished's last striker 40 times. At 37 of those the striker's team was read in the same moment, and it was 48 each time.
- **What EldenNet makes of it, tried** with a shipped castle soldier, 43112010, 6 m off, struck by the Tarnished, in the game's own realm:

| His team | Fight seen | His lines | Danger for a talk |
|---|---|---|---|
| 6 | yes | 2 | yes, before the first blow too |
| 48 | no | none | no |

- **Why it matters more than the lines:** Augur begins a fight only with a foe on a hostile team (en-augur world.cpp:308), and the gates of a talk count only such foes (conversation.cpp:372). So with foes on 48 alone, the box may open and a greeting may come while they strike.
- **The mend:** 48 in the set at core.cpp:279, which is Engine's. It touches nobody EldenNet knows: of the 699 rows with a name none is on 48.
- **It rests on a list,** and the unnamed rows are on 35 teams. Whoever strikes from another one would be missed in the same way. SPECULATION: a rule that takes the Tarnished's last striker for a foe, whatever the team, would close that.
- **Team 0:** some living soldiers read 0 in play, most of them on row 43110010. None of the card's 46 rows is on 0, so the game sets it while it runs. SPECULATION: such a soldier isn't roused yet; none of the 37 strikes came from one. If a foe's team fell to 0 again and again in a fight, the fight would end and begin anew each time.
  *Later (2026-12-24):* Engine's 46266572 has 48 in the set, and takes whoever strikes the Tarnished for a foe from then on, but for the named people and those called to the Tarnished's side.
  *Later (2026-12-24, Lodestar 27):* where a tape held who had noticed the Tarnished, every soldier who had was on 48, and 0 came only at rest. 0 also came and went once within seconds, on a tape that doesn't hold it. So a side that is gone for seconds shouldn't end a fight.
  *Later (2026-12-24):* so it is since Engine's fb3185c4, for 10 s. Tried with the shipped castle soldier (test/foe-side): over a gap of 3.5 s his fight stays one and he calls once; without the rule it is two fights and two calls.

### y1.114 The game marks the fall of all 72 great fights, each by a flag of its own

`2026-12-24` · FACT (what the event scripts of game 2.7.2.0 set, en-0067 and en-0070, DP43 and DP44), LIKELY (that play does the same) · `#devkit` `#datapiler` `#bosses` `#engine` · refs: y1.56, y1.58, y1.111; Engine's K768; S14.3.f

- **Why it matters now:** in Lodestar's round 49 a great foe left the list of characters at the blow that felled it, so EldenNet tells a win by the fall's flag. The catalogue holds 15 of them.
- **All 72 have one, and no two share one:** `docs/research/eldenring/leads/great-falls.json`. 41 are flags of the 9100s to 9200s, the others the foe's own number. 57 are new to the catalogue: 36 are for 30 foes of foes.toml, 21 for people with a profile alone.
- **What foes.toml still lacks** is `earth_shadow` alone, whose fight shows no bar. Its fall was never asked about.
- **None of the 49 that en-0070 asked about is ever taken back by an event script.** The other 23 weren't asked; en-0104 asks.
- **Three have a second way to rise:** 9100 (`margit`) at Morgott's fall too, 1034500800 (`adula`) by two more events of its map, 1038520800 (a mariner) by one more. What those events are for isn't known.
- **`lansseax` and `adula` have two fights each,** every one with its own flag. `lansseax`'s two share the name number 904510600, so the bar's name doesn't tell which fight it is; the map does. Whether the first one's flag rises if she flies off instead of falling isn't told. For `adula` it is LIKELY, by the two more events that set 1034500800. So Engine leaves the four out of the catalogue until it is known (K772).
- **en-0104 is written and waits for a run that is needed anyway** (DP53, 176 flags): what sets the marks of y1.111, + 2005 and + 2002, for all 72, whether anything takes back the 23, and what the further events of `adula`'s and the mariner's maps wait for.
  *Later (2026-12-24):* Lore's catalogue at f0a7f709 holds 68 of the 72, each with the number of the list. The four of `lansseax` and `adula` wait.
- *Later (2026-12-25):* en-0104 has run: no fall of the 72 is ever taken back, both of `lansseax`'s are falls, and `adula`'s is 1034420800 alone (y1.127).

### y1.115 Where Ranni and Melina appear: a table for the owner's new direction, one number that LIKELY says Melina is there, and two of her steps found

`2026-12-24` · FACT for what the maps and scripts hold (game 2.7.2.0, the runs named in the file), LIKELY for what a number means, nothing new seen in play · `#devkit` `#datapiler` `#quests` `#talk` · refs: Lodestar's 28 (the owner: to look at the people with a voice, and no longer at common fighters' words); y1.65, y1.78, y1.80, y1.82, y1.83, y1.85; O242

- **The table:** `docs/research/eldenring/leads/appearances.md`. Ranni and Melina place by place, then 50 others with 228 bodies in all. No new run was needed.
- **`melina.hold_shown` is LIKELY 10009655.** 10009656 is one of the 24 things that she has to say, and the first that her talk goes through. The graces' talk asks 10009655, 10000851 (Margit met) and 3062 to 3065 right before it. The catalogue has no number for the step.
- **`melina.parted` is LIKELY 11009256 or 11009257.** They say that 11009255 was heard, which is offered in a region of Leyndell, 11002740, and nowhere else. The catalogue has no number for this step either.
- **4652 LIKELY says that she is out at a grace:** the graces' talk sets it and clears it as the rest ends, and her own talk asks it before all she says. EldenNet could read it in place of a body.
- **No map holds a body of hers but one helper's,** which has no talk number. So wherever she speaks, the graces' talk brought her.
- **Of the 205 talking bodies of our people, 147 come out by a stage of a block,** and 153 of the 177 that a script brings out are looked at only as the map is loaded. So after a new stage a person LIKELY changes place at the next load or rest, and not before the player's eyes.
- **Bodies of the plain model 1000 with a talk of a known person's block:** eight of Ranni's, four of Blaidd's, two of Latenna's, one each of Bernahl's and Miriel's. LIKELY voices without anybody to look at. 14000750 may be Ranni's in the queen's fight. That answers a part of y1.107, which didn't know who speaks from it.
- **en-0105 is written and waits beside en-0104** (DP50, DP52 to DP54; nothing new to be allowed): what brings out those bodies, what ten of their talks do, and what sets the flags that bring Melina.
- **As data (Engine's K787, Lodestar's 29):** `leads/appearances.toml`, 272 rows for the 52 people. 184 are read in the
  scripts and 88 are LIKELY; 98 have something open, in a field of its own, for a look in the game or for en-0105.
- *Later (2026-12-25):* en-0105 has run (y1.129).

### y1.116 Who stands near EldenNet's personas: 119 of their 202 placed bodies have somebody within 25 metres, and 40 a silent one within 20

`2026-12-24` · FACT for the distances and numbers in the maps' files (en-0050, en-0051, en-0054; game 2.7.2.0), LIKELY for who stands there at the same time, nothing seen in play · `#devkit` `#datapiler` `#roster` `#barks` · refs: Engine's K786 (a silent neighbour kept everybody from speaking first; mended in 4f2ae47e); y1.33, y1.65, y1.115; K400

- **The table:** `docs/research/eldenring/leads/persona-neighbours.json`, 202 bodies of 43 personas and 429 neighbours, to the metre and without a position. No run was needed. `team` is the row's own; an event can change it in play.
- **Two that never stand there together** by their stages are marked `apart`, 33 of the 429. That is told only where both belong to one block. Two people of different blocks may be there at different times too, so the table holds more neighbours than play will.
- **A neighbour without a talk number within 20 metres:** 40 bodies have one. At the Roundtable Hold it is seven, six by the invader's body of `ensha` and `enia` by row 20600079 beside her.
- **What it doesn't hold:** enemies, animals and bystanders with neither a name nor a talk number. The jobs never asked for them. For a map or two that could be asked within DP40, ten named maps and 1,000 characters a job.

### y1.117 An invader has two numbers, one as they come and one LIKELY once they are beaten; and Boc made anew is 3948, not 3949

`2026-12-24` · FACT for what the scripts ask and where the bodies stand (en-0050, en-0076, en-0081 to en-0083, en-0096), LIKELY for the meanings, nothing seen in play · `#devkit` `#datapiler` `#quests` · refs: Lore's 49; y1.65, y1.82, y1.115

- **Invaders:** the map's start puts the body away while one number is set, and no invasion begins then. LIKELY it says that the invader was beaten, and it lasts: the Dung Eater's stage 4248 waits for his own, 1045520180. A second number, LIKELY gone with the map, is asked right before the body comes out.

| Who | Comes | LIKELY beaten, lasts |
|---|---|---|
| Edgar, the shack in Liurnia, 1033440700 | 1033442181 | 1033440180 |
| Bernahl, Farum Azula, 13000710 | 13002181 | 13000180 |
| Vyke, Liurnia, 1038480700 | 1037492181 | 1037490180 |
| The Dung Eater, the capital's moat, 1045520705 | 1045522181 | 1045520180 |
| Millicent, Caelid, 1048380700 | 1048382181 | 1048380180 |

- **Edgar's 3409 is LIKELY his stage for the shack.** It waits for 1045349255, from his talk by his daughter's body, or for Hyetta's 1039409206. No body with a talk comes out by it.
- **Bernahl's signs in Farum Azula** are there only until 13000850, the fight they are for.
- **Sellen and Jerren before the library:** 3467 LIKELY is the open choice. It comes once the queen has fallen (9118) and Sellen is in her new body (1034509256), and 3468 follows when Jerren is dead (3363) or with 7609.
- **Melina's four under Leyndell** stand in the order 35009350, 352, 355, 358 in the graces' talk and in her own. So 35009359 is LIKELY the last to be heard. Her talk asks for none of them whether an earlier one was heard, so they may come out of order.
- **Boc:** the body of 3948 has another row and model than all his others and stands 14 m from the queen's place. The body of 3949 has his old model and stands 61 m off, 11 m from Jerren's after the hunt. So `boc.reborn` is LIKELY **3948**, and 3949 the course in which he stays as he was.
- **Two bodies whose number names another map than theirs:** Varré's 1053440700 in `m60_35_44` and Vyke's 1038480700 in `m60_37_49`. The game has them so: the events that switch them carry the numbers of these maps.

### y1.118 The stages themselves change as the map loads, together with the bodies, so nobody LIKELY waits in the old place with the new stage's words

`2026-12-24` · FACT for what switches a body and for the counts (en-0076, en-0082, en-0083, en-0085, en-0101, en-0102), LIKELY for what follows, nothing seen in play · `#devkit` `#datapiler` `#quests` `#prompts` · refs: Engine's K790.5; y1.65, y1.78, y1.115

- **A person's stage numbers are set by one shared event a person,** such as 3479 for the block of 3460. In en-0082, en-0083 and en-0085 these events have 52, 86 and 3 of the steps told, and the reader counted 54, 88 and 3 steps as done while the map starts. By the counts alone at least 113 of the 141 are such steps, and LIKELY all of them.
- **So a stage and its body change at the same load.** What a talk sets is another matter: a number such as 1042369407 is set at once, and the stage that waits for it comes with the next load.
- **For EldenNet:** a stage of ours that reads a block's stage can't run ahead of the body. One that reads a talk's number can, while the person still stands there, and says rightly what was just said. It is wrong only where it also names the next place.
- **Two stages of ours run ahead** (feat/lore 3a198bf6). `rogier`'s `hold` and `nepheli_loux`'s `hold_after_castle` read `world('castle_fallen')`, which is 9101 and comes as the castle's lord falls, and both name the Hold in `at`. Their bodies in Stormveil stand until the next load, by 3905 and 4225. Until then both are refused where they stand, since in a great dungeon the map tells the region. Their own numbers for the Hold are 3907 and 4226, and no step in the catalogue has them.
- **How that was looked for:** every stage of the personas whose `at` differs from the stage's before it and whose condition names no number of a block. Of the 251 stages these are the only two where the number comes before the body goes.
- **The body tells it, too:** in `leads/appearances.toml` each of 146 talking bodies of 43 people has the stages that bring it out in `any`, and 34 of the 43 have more than one body.
- **Bodies that a script also switches while the map is up,** calls and invasions left out: 20 bodies of 13 people.
  - They come: `albus` 1035420700, `blaidd` 1044350700, `boc` 1043370750, `ensha` 11100765, `goldmask` 11000715, 1040540700 and 1051560710, `latenna` 1047580705, `patches` 31000800 and 31000850, `rennala` 14000700, 14000701, 14000800 and 14000801, `tanith` 16000701, `yura` 1043380700.
  - They go: `albus` 1035420700, `azur` 1037530700, `latenna` 1036410700 and 1047580705, `lusat` 31110700, `patches` 31000800 and 31000850, `rya` 16000722, `tanith` 16000701, `yura` 1043380700.
- **What would settle it in play:** one round with a watched talk, the time at which the block's stage changes, and the time of the next load.

### y1.119 Jerren stands in the ruins for as long as 3369 is set, and Sellen's 3467 doesn't ask for him

`2026-12-25` · FACT for what is read (en-0071, en-0076, en-0082), open for when 3369 ends · `#devkit` `#datapiler` `#quests` · refs: Lore's 51; y1.117, y1.118

- **His body in the ruins** (1041330710) comes out by 3369 alone, while he is alive, and is put away as the map loads once 3369 is clear. No step read asks for a number of Sellen's.
- **3467** waits for four numbers: 3460, 3466, 9118 and 1034509256. None is Jerren's, so it can be set while he still stands there. 3466, the stage before it, does wait for his 3369.
- **His next stage** is set by his own event, 3379, which clears 3365 to 3377 and sets one. For 3369 and 3371 that is read; what the event asks before it does so was never asked. The lead file has 3370 and 3372 as stages too, and nothing read says that a script sets them. No body read comes out by either.
- **In the academy** two more bodies of his (14000715 and 14000716) are switched by no step read. LIKELY they are the fight's own, as the wiki tells of two signs there. The one that stays (14000717) comes by 3371.
- **So for our stages:** nothing of his should hang on 3467. `at_the_body` holds rightly for as long as 3369 does. If a number stands between it and 3371, no body read stands anywhere to be spoken to in that time.
- **en-0106** (DP53 and DP54, one second, no Smithbox) asks what sets 3365 to 3372 and what his four talks set, clear and check. It passed the check here and waits for a run that is needed anyway.
- *Later (2026-12-25):* en-0106 has run: 3370 comes as Sellen lives on in her new body, 3371 with 7608 (y1.128).

### y1.120 Every talking body against our own stages: only Alexander on Mt. Gelmir would be kept silent for a whole visit; and job en-0107

`2026-12-25` · FACT for the bodies, the numbers and what EldenNet's own code answers (feat/lore 4ed1d109 merged into test/foe-side, in a copy); LIKELY for what follows in play · `#devkit` `#datapiler` `#quests` `#prompts` · refs: O219, O242; Lore's tracks.md §9, §30, §32; y1.65, y1.69, y1.78, y1.104, y1.115, y1.118

- **What was tried:** 201 pairs of a body and one number that brings it out (146 bodies, 43 people), each through the stage logic with the shipped content: which stage holds, and does O219's guard refuse the person on the ground where the body stands. A stage without an `at` of its own has the one of the stage before it.
- **One real fault: `alexander`.** His body in Mt. Gelmir (1035530700) comes out by 3669 or 3670, his body in Liurnia (1039440700) by 3669 alone. Our `stuck_again` (3669) stands in Liurnia, and Gelmir isn't beside it, so he is refused in the lava until 3670 is set. What sets 3670 was never asked. If a talk of his leads to it, it LIKELY comes only with the next load (y1.118), and he is silent for the whole first visit.
- **The mend, tried:** `lava` with `when = "passed('alexander.lava') || (passed('alexander.stuck_again') && region('gelmir'))"`. Both places then have the right stage, and the core's whole suite passes (925 cases).
  - **Not with `reached('gelmir')`.** That holds for the rest of the journey, so whoever saw Gelmir before freeing him would find him refused in Liurnia instead. Tried, and it does so.
  - **What `region()` costs:** if the Tarnished leaves Gelmir before 3670 is set, his stage goes back to `stuck_again`. Whether the journey page minds a step that comes and goes wasn't looked at.
- **Silent at first, as O219 has it,** until the game's own talk sets the number our stage reads, which LIKELY happens at once: `ranni` in her tower (3747; ours read 1034509405, 1034509410 and 1034509411), `sellen` in the puppet (3466; 1034509256), `yura` near the academy's gate (3627; ours reads his item's 1035467700). No mend is needed.
- **Silent on purpose:** `patches` at the cliff (3688; tracks.md rule 5: a trap is never told before it is sprung), and the body of `dung_eater` in its cell (4246 and 4249; §30: the body takes no generated speech).
- **The other refusals are the trial's own,** as it gives a person's later numbers with a first stage, or an earlier body with a later number: `boc` 3945, `corhyn` 4205, 4209 and 4210, `fia` 4129, `millicent` 4185, 4187, 4191, 4192 and 4197, `rogier` 3905, `rya` 3425, `sellen` 3465 and 3467 to 3469, `thops` 3805.
- **Never asked until now:** what sets the stages of thirteen people, among them Blaidd, Alexander, Fia, Varré and Patches (66 numbers). **en-0107** (DP53 and DP54, no Smithbox) asks it, and lists ten talks of Ranni, Blaidd, Alexander and Fia. It passed the check here and comes with Lodestar's package 61, beside en-0104 to en-0106.
- *Later (2026-12-25):* en-0107 gave too many rows; en-0109 has run in its place. 3670 waits for his own word in the lava, so the fault is as told (y1.128).

### y1.121 Three answers for Engine: Yura is nowhere in Limgrave after 3627, Boc's first place in Liurnia is a place of 3947, and the size of Sellen's changed body was never read

`2026-12-25` · FACT for the bodies, the numbers and the steps read (en-0050, en-0076, en-0081, en-0083, en-0085), LIKELY where it says so · `#devkit` `#datapiler` `#quests` · refs: Engine's K795.5; DP8, DP24, DP50; y1.75, y1.115, y1.120

- **`yura` near the academy** (row 523180020, body 1035460710) comes by 3627. What sets 3627 was never asked; en-0107 asks it. **He isn't back in Limgrave at a later step:** his bodies there come by 3625 and 3626 alone, and his last one, 3630, stands on the plateau. No body read comes by 3628 or 3629.
- **`boc` in Liurnia** (row 41109020, body 1039400710): his script asks more numbers than a job may tell. But the event beside it (1039403711) sets the lead to his second talk while **3947** is set, as the one beside each of his other four bodies of 3947 does, and on no other map. So LIKELY 3947, `boc.attendant`, brings him out there, and 3945 and 3946 don't. `leads/appearances.toml` and `.md` say so now.
- **Two people more, told by the steps that put a body away:** `rya`'s 16000721 is put away while 3427, 3428 and 3430 are all clear, so it LIKELY comes by one of them, and some further numbers choose between it and 16000720. `jar_bairn`'s 1039440705 and 1039440708 are asked with 3825, 3826 and 3828. Both are in the two files as LIKELY. For Bernahl's, Goldmask's, Gostoc's, Gowry's, Hewg's and Irina's bodies of this kind the steps read don't settle it.
- **How big a body is** was never read, for anyone. The devkit has no command for it, and none is needed: **en-0108** asks the table of characters for the height and the width of 54 rows, Sellen's 37301024 first, then Iji, Miriel, Alexander, Gurranq, Rennala and others of unusual size. It fits DP8 (rows picked by number) and DP24 (fields checked in the same job). It needs Smithbox, so it waits for a run that needs Smithbox anyway.
  - **Not yet known:** whether the second of its two fields has the name the job gives. If it doesn't, the job stops and says so. Here it was tried on invented rows with another field in its place.
- *Later (2026-12-25):* 3627 comes with 7607 alone, LIKELY the invader by the river beaten (y1.128).

### y1.122 Every body against the stages again, on Lore's new ones: all right but one, and Boc's `in_liurnia` LIKELY never holds where he stands

`2026-12-25` · FACT for the check and the numbers read (en-0050, en-0076, en-0081, en-0083), LIKELY where it says so · `#devkit` `#quests` · refs: Lore's 52, Engine's K800; y1.118, y1.120, y1.121

- **The check of y1.120 was run again** on feat/lore ebd82e52, now with the Tarnished on the body's own ground, as a stage may ask for it. Alexander is right on Mt. Gelmir and in Liurnia at 3669, Sellen at `ruined`, Bernahl at the manor. What is still away is what y1.120 names, on purpose or the trial's own. Yura's row has no step's name in the trial's table yet; `step_grounds.toml` has it, and passes. The core's whole suite passed (927 cases).
- **`boc.in_liurnia`** asks for `boc.collapsed` passed and the Tarnished in Liurnia. But all of his bodies on that road LIKELY come by 3947, `boc.attendant`, which is the later stage and holds then. So whoever meets him by the lake finds him at `attendant`.
- **And it can hold when it isn't true:** 3946 stands from the cave on, whether or not he has his things again. What says that he has is 31159206, set in his talk in the cave; 3947 waits for it. A Tarnished who walks on to Liurnia without giving them back would have him at a stage that says they won them.
- **When he takes service** isn't told by a number that was read. The wiki has him offer it at the first of his places, by the lake, in the talk there (a lead, not a fact). His talk sets 1039409255 to 1039409259 around that place, and which of them says it was never asked. Words for `attendant` that are true before and after his offer need no number.
- **Which of Rya's two bodies stands in her room** (16000720 or 16000721) isn't told either: both wait for 3427, 3428 or 3430, and the steps that choose ask more numbers than a job may tell.

### y1.123 The one in the stone overheard every talk and heard the land's news; and five tests that wip/b27 left behind

`2026-12-25` · FACT for the code and the tests (wip/b27 90d01175, built with GCC), LIKELY where it says so · `#companions` `#prompts` `#tests` · refs: O242, O245, O250, O252; Lore's B97; WHY§1748; y1.118, y1.122

- **What was read:** the change from ac2b7aad to 90d01175, for the people who speak without a body: Melina at the graces, Ranni's doll, Latenna, and Sellen in the stone. By B97 Sellen takes in there "nothing but what the Tarnished says to her".
- **Fault 1: she overhears every talk.** `Augur::resolve_audience` lets anybody without a body hear what is said near the Tarnished, and she is placed where they stand. So she is in the audience of the Tarnished's talk with somebody else, and the memory's job may make a memory of it.
- **Fault 2: the land's news reaches her.** `Conversation`'s `news()` gave her "Since you last spoke with the Tarnished, you have learned of the fall of the red general …", for foes who fell while she lay in the stone.
- **The mend, tried:** a mark on `augur::Subject` (`shut_in`), passed over where the audience of speech is made, and no news for one shut in. Four lines on `test/shut-in` efaf1084, with two cases that fail without them. What the Tarnished says to her still reaches her.
- **Left open, for Engine and Lore:** her prompt also has "In the land, you have heard: …" and lines of lore that hang on a foe's fall. Those come from the state of the world, and it isn't known there what fell before she went in and what after.
- **Read and found right:** what Melina keeps for the next grace (told again until a line of hers tells it, for 20 minutes of play, gone on a forget and at the title), the pauses between two travellers' thoughts, and that companions don't hear each other.
- **Five of the core's cases fail on 90d01175 itself,** and none for a fault in the code. Three are O250's: every shipped card has `scripted = "none"` now, and `types.toml` has a `[[named]]` of its own above the place where the tests add theirs. One forgets somebody with no store, which the core refuses. One looks for a land's line at a grace while the greeting still has the floor. Mended on the same branch, faf5e673. With both commits the core's 943 cases and Augur's 86 pass with GCC. clang-cl, Wine and the other suites were not run on it.
- **Boc in the cave** (Lore's 53.4): his body there (31150700) is switched by steps whose questions were all told, and none asks for 31159206. 3947 waits for that number, and LIKELY comes only with the next load (y1.118). So LIKELY he stays there, with his things back, until the Tarnished rests or leaves, and Lore's new stage `things_back` has its place in that time.
- **Later (`2026-12-25`), Lore's 54:** what falls after she went in she learns from the Tarnished or not at all. The word for that exists already: a stage's `hears = "none"`, "cut off entirely" (MEM §12.5). Set at `stone_given`, and `hears = "all"` at `new_body`, since a stage takes the earlier one's, it keeps the since-line, "In the land, you have heard: …" and the lore of a later fall from her. The check in `news()` isn't needed then, so the mend in code is three lines, all for Fault 1. Tried on `test/shut-in` 0ab0a775: the core's 943 cases pass with GCC. By reading alone: lore of what an earlier talk already told her stays open to her (the Kept path), and the block itself is empty in the stone, for old news too.

### y1.124 Two more ways in which a typed line was lost, and why three looks at a torn reading are often no better than one

`2026-12-25` · FACT for the code, the tests and the owner's counts, LIKELY where it says so · `#conversation` `#gal` `#tests` · refs: Engine's K807; WHY§1840; y1.91, y1.123; 0013§20

- **Lines typed that never went** (wip/b27 10fed1e6, read and tried). The commit puts every such line back in the box, and two ways were left:
  - A line that waits behind a reply went with it when the pages were held too long, 10 s under the game's own talk or 30 s with the overlay hidden. The talk went on and the line was gone. Now it goes to the partner.
  - Another was picked for a line and walked off before the page up had ended. That line came back as the old box's draft; one typed behind it didn't. Now both do, in order.
  - On `test/kept-lines` e465fb17, two cases that fail without the mend. The core's 945 cases pass with GCC.
- **The rest of wip/b27 that was read:** the gate that shuts by the core's tick, the record of silence held against the game's own, and the rows of people with a voice kept from a card's word. No fault found by reading.
- **Torn readings in the real game,** which y1.91 left open: beside 21,519 good readings 176 tries were torn and 47 readings lost. 13 of the 47 were held back for a change of the lifecycle and not torn. So some 34 were torn three times running, which
  is 102 of the tries, and a second or third look saved between 37 and 74 readings.
  - **So a third to a half of what was torn once was lost,** though a reading is torn once in some 200 to 300. The three looks aren't independent: they LIKELY fall into one stretch in which the game changes its list, longer than three readings. A fourth at once would mostly be torn too.
  - **The mend, tried:** torn three times, a reading is due again at the thread's next step, some 33 ms later, twice at the most, and lost only when the whole period went by unseen. It costs nothing while nothing is torn. On `test/torn-later` 50e8f4cf; the reader's 383 cases pass with GCC.
  - **Not taken:** a look at the list's ends around its own copy alone. It would tear less, but it would let a list through that the game has half filled, and people near would flicker away.
- **The game's own lines in order (O256):** what the reader can do and what is missing is in 0013 §20.

### y1.125 Six more ways in which the chat box lost words or opened by itself, found by a player at random

`2026-12-25` · FACT for the code and the tests (wip/keys 36a0455b with my mends, merged) · `#conversation` `#overlay` `#tests` · refs: Engine's K807, K811; y1.124

- **How they were found:** a test that plays at random, `test_walk.cpp`: someone types, sends, closes, opens and walks about while the model, the game and those near do as they like. Two things have to hold after each walk: no word typed is
  lost without a word, and the box never opens by itself. 200 walks in the suite; `EN_WALKS=6000` looks further. Before the mends 19 walks in 6,000 went wrong, now none does.
- **What was wrong, each with a case of its own that fails without the mend:**
  1. A line sent while a pick ran was overtaken by the one behind it (d5b74b97).
  2. The words being typed were wiped as the box moved to another who hears (ff144442).
  3. The box opened again by itself after Esc or after the game's window had gone (ff144442).
  4. A reply that failed after Esc left the talk open for 120 s (ff144442).
  5. A line sent while the last page played out and the box moved was dropped (the merge fe45fd78).
  6. A line with `@`, sent while a pick ran, was lost when the pick named somebody else (the same).
- **Where it stands:** `test/lines-on-keys` holds all of it on wip/keys, with the conflicts settled: a box that went with its line stays so when the talk moves on.
- **Left behind by wip/keys and wip/b27 themselves,** mended there too: the row stamp's test doesn't build with clang-cl (doctest needs `<ostream>` for a `string_view`), and three counts of settings were stale (88 in all, 66 of them the core's).
- **A method worth keeping:** a random walk finds what lies between two features. Each of the six needs three or four things in one order, and no case written by hand had them. Its false alarms were of the test's own making, and each cost a look: what it takes for lost has to be what the design calls lost.

### y1.126 The next lines of a talk, tried on invented scripts; the subtitle at the bottom of the screen; the way to a recording

`2026-12-25` · FACT for the trial and the counts named, the rest leads as marked in 0013 §20.7 · `#devkit` `#talk` `#menus` `#voice` · refs: O62, O256; Engine's K811, K818; Lodestar's 34; 0013 §20.6, §20.7; WHY§24, WHY§1001; ER03 §3, §4

- **The trial** (`next_lines`, `test/next-lines` 899e2955): with the flags' values it tells which calls of a talk's script would speak next, in order, and why it stops. It is a day's work, as asked. It stops at whatever it doesn't know, and with fewer
  flags known it says fewer lines and never another one. How a script runs is still a guess, which only the trial of 0013 §20.4 can bear out.
- **The subtitle:** nothing in our files says which menu file shows it: the devkit reads none. The menus' object in the game keeps a talk's line and an event's line apart. By the definitions a row of the talk sheet can force its subtitle on **even when the player
  has subtitles off**, and no field hides one; so the game's own option isn't a sure way to hide a line, and holding the text back by its number is. The choices of a talk come from another table of texts.
- **The recording:** from the voice's number by the sound's name to a hash, by the banks' lists to a piece of audio. The two archives below the game's own folder, LIKELY the sounds', opened in the key check already (y1.6). The banks' lists and the packing of the audio are unread.

### y1.127 The great fights: 42 of the 72 say when they are on, 27 when they have turned, and no fall is ever taken back

`2026-12-25` · FACT for the scripts of game 2.7.2.0 (en-0104, DP53), LIKELY for the meanings · `#devkit` `#flags` `#combat` · refs: y1.111, y1.114; `leads/great-falls.json`

- **"The fight is on", the holder's number + 2005, is set by a script for 42 of the 72.** Nearly always it is the shared event 9005800, only while the fall's flag is clear, and 9005822 takes it back as the map starts while the foe isn't beaten. Beside it
  stands a number at + 801 or + 851 that LIKELY says the player has met this foe before.
- **Radahn's is 1052382805,** set and cleared on the festival's two maps, so 43 with his.
- **Those without it** are fights in the open and in the old gaols, and two others: `siluria` and `fortissax`. In the open: `alecto`, `bols`, `adula` twice, `smarag`, `foe:cleaver_one`, `lansseax` twice, `maggie`, `adan`, the drowned mariner three times, `godefroy`,
  one of the catacomb assassin's (1040520800), the road's sentinel, `foe:windmill_one`, `agheel`, `darriwil`, the gate's sentinel, `ekzykes`, `oneil`, `hugues`, `theodorix`, `greyll`, `vyke` and `borealis`. For these the fight has to be told by the foe itself, as now.
- **"The fight has turned", + 2002, is set for 27,** and no script takes it back there. **In seven of the gaols + 2002 is only ever cleared,** so the number means something else there: it may be read only where + 2005 is there as well, or by a list.
- **No fall's flag is ever taken back:** the 23 that en-0070 hadn't asked about are asked now.
- **`lansseax`:** 1037510800 and 1041520800 are each set by the shared event of a field foe's fall and by nothing else. LIKELY both are falls.
- **`adula`: 1034420800 alone tells the fall.** 1034500800 is set by two more events: one LIKELY as she flies away, the other once 1034420800 is set. Whoever reads 1034500800 as her death is wrong after the first fight.
- **The mariner's 1038520800** has a second setter that asks for no flag (1038522344). What it means isn't known.

### y1.128 What moves fourteen people on; two of them are put back a step, and our stages don't follow

`2026-12-25` · FACT for the scripts (en-0106 and en-0109, DP53 and DP54) and for our code, LIKELY for the meanings · `#devkit` `#flags` `#quests` `#personas` · refs: y1.119 to y1.121; `test/back-again`

- **How it was asked:** en-0107 failed on the owner's PC with 3,784 rows, and a job may give 3,000. Most were a block being cleared as a whole, once for each step, and that was my job's fault: it asked for clearings, which say nothing about a stage. en-0109 asks for
  what sets them alone and gave 373 rows.
- **`blaidd` goes back, and it is a fault of ours.** At the castle he stands at 3611. As a map loads, the game puts him back to 3605, his first place, while neither 12029157 nor 1051369358 is set. The
  first is set by his own talk, so LIKELY this is the player who passed him by without a word. Our stages `awaiting_festival` and `general_fallen` read
  `passed(...)`, which holds on. In the woods he would speak as if he stood at the castle, and in his lady's tower and under the earth he would be taken for away and say nothing, until 3611 or 3613 comes.
- **`edgar` goes back too,** from 3408 to 3407 while 1045349256 is clear, as was read before, and `bereaved` reads `passed(...)`.
- **The mend, tried** on `test/back-again`: both read `flag(...)`, Blaidd's with 3611 or 3612. A case holds five ways of his and two of Edgar's and fails without it. The core's 958 cases pass with GCC. The content is Lore's to change or leave.
- **Searched for others:** all share files that were read, 40 blocks and 205 stages. `ranni` goes from 3746 to 3745 and `millicent` from 4193 to 4191, and no stage of ours reads those. 21 stages ask more numbers than a job tells, so they stay open.
- **`alexander`:** 3670 waits for 1035539204, which his own talk in the lava sets. He comes to the festival from the tunnel or without it.
- **`yura`:** 3627 waits for 7607 alone.
- **`jerren`:** 3366 with the festival, 3367 with Radahn's fall, 3368 by his talk, 3369 by 1044369231, 3370 once Sellen is in her new body (9118 and 1034509256), with no body of his on any map, 3371 with 7608, 3372 after his last talk or if Sellen is dead.
- **7601 and 7607 to 7612 LIKELY mark fights won against invaders or beside a summon:** 7601 `varre` beaten, 7607 the invader by the river (`yura`), 7608 Jerren's side and 7609 Sellen's, 7610 and 7611 `millicent`'s, 7612 the invasion that counts for `varre`.
- **`fia` leaves the Hold in three ways:** after what her talk sets (11109015), as the forge burns, or with `d` dead (4043), once the festival is prepared or 3063 stands. So she can go without the dagger. 4128 comes with the champions' fall, 4131 with `fortissax`'s.
- **`patches`, `varre`, `bernahl`, `kenneth`, `diallos`:** what their steps wait for bears out our stages. None is put back.

### y1.129 The voices without a body, and what brings Melina

`2026-12-25` · FACT for the scripts (en-0105, DP50 and DP52 to DP54), LIKELY for the meanings · `#devkit` `#talk` `#bodies` · refs: y1.115, y1.117; `leads/appearances.toml`

- **Six bodies are switched by a stage:** `blaidd`'s in the gaol while 3615 stands, until his talk has set 1044359260; `latenna`'s two while 4106 stands, each until its own talk was heard; `bernahl`'s LIKELY while 3887 stands; `fia`'s at the roots while 4130 stands; the
  capital's king after his fall.
- **Eleven are switched by nothing** and stand there always, all of them plain bodies: eight of `ranni`'s, the answering doll and the one in the academy's fight among them, two of `blaidd`'s and `miriel`'s. When they are heard hangs on their talks, and most of `ranni`'s are in no file. So nobody should be
  taken for present because such a body stands near.
- **`melina`:** 4653, that she comes by herself, is set by the graces' own talk, with 953, which comes as the player rests, and only without 1042369415 (`ranni` at the church) and 11102790 (set on the Hold's map). It
  asks 110 (`story.forge`) or, in a form for the end, 108 (`story.frenzy`). The marks of the regions where she speaks are set and cleared by the maps, LIKELY as the player enters and leaves, and most
  ask for nothing else.
- **`ranni`'s height after the ring:** 1035420150 is set once, by an event that asks no other flag. LIKELY it waits for the ring being given.
- **`boc`'s service** (1036489210) needs 3947 and is set by each of his five talks.

### y1.130 The table of appearances against a real game: it holds for Melina, Margit and the Hold, six rows were wrong, and every body has its exact condition now

`2026-12-25` · FACT for what the round saw and the scripts say, LIKELY for the meanings · `#devkit` `#bodies` `#talk` `#combat` · refs: Lodestar's 37 (round 51); y1.115, y1.117, y1.127, y1.129; `leads/appearances.toml`

- **Borne out in play** (round 51, 700 flags, three characters): Melina's flags at the church in the east of Limgrave, in the order the table has them; 10002855 within a second of Margit's bar; 10000716 by its sign; 15 rows of the Hold.
  - **So + 2005 says that the fight has begun,** FACT for Margit and LIKELY for the 41 others. 10002852 comes with 10002703 as he begins to speak in the middle of the fight. A load clears all three.
- **Why six rows were wrong:** the table named the stages a body comes by and left out what else the same step asks, though the runs had told it.
  - `d` 11100736 stands dead at 4048 only until 400349, what lies on him taken.
  - `roderika` 11100711: at 3709 only with 11109279; 11100712 only without.
  - `yura` 11100730 never stands: a script puts it away as the map starts, and nothing read brings it out.
  - `ensha` 11100766: a row of the kind that invades, switched by nothing read. It isn't there until it is called, LIKELY.
  - `dung_eater` 11100745: the script puts it away as well with 4245 standing, so on something that is no flag. Not known.
  - `rogier` 11100755: seen with 3907 clear and 3903 set, so LIKELY his body stays when he is dead. One step of it asks too much to be told.
- **The mend:** every body's condition is worked out anew from each way through its steps. Of the 228 bodies of others 65 had something to add or to correct: `with` and `without` beside a number, `asked` where the file doesn't tell which way, `corpse`, `never`. Five more helpers by a sign and one invader are told as such.
  - `gideon_ofnir`'s seven further bodies in the ashes never stand by themselves either.
  - `blaidd` in the gaol is a voice alone (1044350701) until 1044350715, and stands there himself (1044350700) after it.
- **118 and Melina:** a character with 118 set had no row to call her. The graces' talk never asks 118. It asks 110 before anything of hers, and the game sets the two in events that follow each other. There 1046389200 stood from the start too, so her words at that grace had LIKELY been
  said, and that alone is reason enough.
  - *Later (2026-12-25, Lodestar's 38):* 1046389202 and 1046389203 were clear there, so nothing had been said. 110 and 118 were both set where no row came, and both clear where it did, 4653 clear in each: 110 is LIKELY the reason, one run each way.
- **What to keep:** a table made of the answers has to carry the whole question. The rows looked right because the stage alone is right most of the time.

### y1.131 Stages that begin while their person still stands at the last place: Millicent at the shack, Corhyn on the bridge, Blaidd in the gaol

`2026-12-25` · FACT for the scripts and what EldenNet's own code answers (feat/lore 5b938834); LIKELY for what follows in play · `#devkit` `#quests` `#prompts` · refs: O219; y1.65, y1.69, y1.104, y1.118, y1.120, y1.130; branch test/still-there

- **What was asked:** the exact conditions of y1.130 against our stages. A body stands where it is until the next load, so a stage that hangs on what a talk sets begins too early. y1.120 tried each body's own numbers alone, so it couldn't see this.
- **`millicent`:** in the shack her own talk sets 1050389266 while 4187 stands. Our `on_plateau` hung on it: she is in Altus at once, and O219's guard refuses her in Caelid for the rest of the visit, LIKELY right after her goodbye. The next load sets 4197, and with it she stands on the plateau.
  The mend: `on_plateau` hangs on 4197 (`millicent.went_on`).
- **`corhyn`:** with 4208 he still stands on the plateau's bridge (1040540705) while 1040549254 is set, and on the capital's height (11000725) as well. Our `capital` began at 4208, so on the bridge he was told that he stands in Leyndell. He wasn't refused, as the two regions lie side by side.
  The mend: `capital` waits until 1040549254 is clear, as `snow` waits for 11009554. What sets it was never asked.
- **`blaidd` in the gaol:** the body that can be spoken to comes with 1044350715, after the voice's own talk (1044359260) is over. Our `imprisoned` has him shut in still. It is Lore's text, so it was told and not mended. *Later (2026-12-25):* Lore gave him a stage after it, `let_out` (feat/lore 4bb4727b).
- **Tried** on test/still-there, on top of feat/lore 4bb4727b: the core's 930 cases pass with GCC. With the content as it was, the new case fails with Millicent `on_plateau, away`. The pilot's test catalogue has to know every number that a stage asks for, or 156 other cases fail.
- **No other stage does so,** of the 16 that move their person to another region on a number that is no step of the quest's own. Those that name another place within the same region weren't looked through.
  - *Later (2026-12-25, Lore's 58):* both mends and the case are on feat/lore 9a94bd7c.

### y1.132 Three tests that only GCC's suite runs, and one of them had found a fault: near the end of her road Latenna forgets that she joined

`2026-12-25` · FACT (run on 76b1c7aa and 028f1fc0) · `#devkit` `#testing` `#quests` · refs: O209, O252, O254; MEM §7.4; dfb9f442, 767a24b7; branch test/three-fails

- **Clang-cl's suite and Wine's leave out the tests of the tools.** 76b1c7aa passed clang-cl's 185 of 185 and Wine's 95 of 95, and failed 3 of GCC's 122. All three came with the work of 2026-12-25 on `wip/b27` and `wip/keys`, none with a merge.
- **`en_tools_stages_as_the_game`, a fault of the content.** `latenna`'s stage `in_the_snowfield` asks `passed('latenna.in_the_snowfield') || (passed('latenna.trusting') && reached('snowfield'))`, and the first step has no number.
  The other half makes the stage begin. But what a character knows of itself from a stage on, at a spoiler of 2 or more, asks that every step named in that stage's condition can be read (MEM §7.4), and this one can't.
  So with the capital's king fallen and the snowfield reached, her `trusting`, `trusting_bound` and `other_half` shut, and with them that she has joined, what binds her and what her errand is.
  - The mend: the step without a number stays out of the condition until it has one. No other stage puts such a step beside one that can be read.
  - Another way, not tried: the core asks only whether the condition holds with every unread step taken as unknown. That would do for every "or" at once.
- **`en_scn.three_who_travel_along`, a fault of the runner.** It names only those a scene spawns, so whoever speaks with no body was "unnamed", and `speaker=sellen` matched nothing. Its line "no new land from her" held for the same reason and proved nothing.
  Named by their ids, all four lines hold.
- **`en_tools_speech_cli`, a test left behind.** O254 moved block 2's cap from 120 to 130 and took away one of the three cache marks.
- *Later (2026-12-25, K841):* Engine had found the same three and mended them alike on `wip/play8` (ff090221, d1e9099c), so test/three-fails isn't needed.
- **What to keep:** a head counts as passed only when GCC's suite has run on it too.

### y1.133 The festival in Caelid by number: what says that it is on, the fight's mark, a flag for every sign, and who comes to the dunes when

`2026-12-25` · FACT for the scripts of game 2.7.2.0, LIKELY for the meanings · `#devkit` `#quests` `#combat` `#bodies` · refs: Lodestar's 39, K841; en-0067, en-0070, en-0076, en-0104, en-0106, en-0109; y1.56, y1.114, y1.118, y1.127, y1.129

- **Prepared:** 9410, set by the shared event 3040 and never taken back; what that event waits for was never asked. **Open:** 9411, set by 3040 or by 1051363700 on the castle's map, and taken back by 3040.
  - `jerren`'s 3366 is set from 3365 with 9410, as a map loads, and goes with 9130. So 3366 says "prepared and not won", and not "open".
  - `blaidd` tells the two apart at the castle: 3611 while 9411 is clear, 3612 while it stands. One body serves both.
  - 9413 comes from 3040 too. Tragoth, Okina and Therolina stand in the castle while 9410 stands and 9413 doesn't.
- **`jerren`'s opening:** his talk asks 9410 and 9411 and sets 1051362702. LIKELY 1051363700 waits for that and sets 9411. It sets 60821 right after, not one of his own numbers. 1051369235 and 1051369236 are his words after the win: 1051369235, or 1051369204, brings 3368.
- **The fight has begun: 1052382805,** and not 1252382805. It is set on `m60_51_37` once 1052382610 stands, LIKELY the crossing to the dunes, and is taken back as `m60_52_38` starts, while the fight isn't won.
  - **No script sets a mark for its turn:** 1052382802, 1252382802 and 1252382805 were asked in en-0104, and nothing sets or clears them.
  - The holder is 1052380800, the bar comes by event 1252382810. The win sets 1252380800, 9130, 61130 and 9412 in one event.
- **The helpers have one flag for each sign:** 1252382100 + 8 × the place of the sign (0 to 9) + the helper: 0 `jerren`, 1 `blaidd`, 2 `alexander`, 3 Tragoth, 4 Okina, 5 Therolina, 7 `patches`. By the pattern 6 is `lionel`, never asked. The body comes out while such a flag stands and the fight isn't won.
  - 1252382180 + the helper and 1252382190 + the helper have to be clear for him to come out by another event. LIKELY one says that he is called and the other that he has fallen; which is which isn't known.
  - Four need one more flag: `blaidd` 1051369359, `alexander` 1051369259, Tragoth 1052389200, `patches` 1052389250. `jerren` needs 1252382890. What sets these five was never asked. Okina and Therolina need none.
  - Their bodies are 1052380200 + 20 × the helper, and `lionel`'s is 1052380320.
- **After the win:** 3613 (`blaidd`) and 3668 (`alexander`, from 3667 with 9130) are set as a map loads, and their bodies on the dunes come out as the map starts. So LIKELY neither stands there before the next load.
  - `alexander`'s talk there sets 1051369265, 1051369266 and 1051369267; 1051369266 brings 3669. `blaidd`'s LIKELY sets 1052389305, or 1052389306 and 1052389307.
- **`blaidd` by the river, 3610:** 12029155 is his first talk there, 12029156 LIKELY its repeat, and **12029157 says that he was told of the festival.** Before it his talk asks 1034509330 (`seluvis`), 1034499224 (`iji`) and 1044369223 (`sellen`): LIKELY one who told the Tarnished of the stars.
  - With 12029157 and 9410 the next load brings 3611, and with 9411 then 3612. 1051362739, on the castle's own map, does the same, LIKELY for the player who passed him by.
- *Later (2026-12-26, seen in play by Lodestar, round 53, one character):* the fight's mark, 1052382805, stands while the bar is up, past the player's death and until the load that follows (seen twice), and the sign flags are right for all six who were called: FACT. 1051362739 does the work of 12029157, as
  reckoned. 1051369359 comes at the end of the festival's opening film, for which 3618 stands; 1052389200 and 1052389250 come with the load before the fight.
  - 1252382190 + the helper says "called": it stands while he fights and some 40 s after his fall, until the sign is back. 1252382180 + the helper isn't "fallen": for two it stood for the six seconds between the sign and the arrival,
    for `patches` as he went home. 1252382895 came six seconds before `jerren`'s 1252382890; nothing I have read asks it. `en-0118` asks for all of them, with the next run that is needed anyway.
- *Later (2026-12-26):* answered by `en-0118`, y1.167.

### y1.134 The two marks of a great fight as data: on for 43 of the 72, turned for 27

`2026-12-25` · FACT for the scripts of game 2.7.2.0 (en-0104), LIKELY for the meanings but `margit`'s · `#devkit` `#flags` `#combat` · refs: K841; y1.111, y1.127, y1.130, y1.133; `leads/great-marks.json`

- **What is in it:** 44 fights, each with its fall and the number of one mark or both. No number stands there by the pattern alone: a script sets every one. `fortissax` has the turn without the beginning.
- **28 have neither.** They are told by their falls, so that nobody makes a number for them by the pattern.
- **The pattern goes by the fight's holder, with two tiles that differ:** the fire giant's marks follow his fall, 1252522805 and 1252522802, and Radahn's follows his character, 1052382805. Both ways were asked for both.
- **How to read them:** the beginning only while the fall's flag is clear, since nothing takes it back at the win itself. It goes as the map starts again.

### y1.135 The box with nobody in it (O255), walked at random: one fault, a text left with somebody was wiped by a line from another box

`2026-12-25` · FACT for the core on `wip/play8` 2befd3b3, seen in its tests and not in the game · `#conversation` `#tests` · refs: K828, K841, K848, QY178; O255, y1.125; `test/walk-nobody`

- **The walk has a second kind now.** Both people come and go: within the talk key's reach, within hearing, beyond both, or gone. So the box opens with nobody in it too, and half of these walks begin with a text left in somebody's box. Lines go with `@` and without, also in the moment in which their addressee leaves.
- **What it checks beside the lost words:** a line reaches only one who heard it, one with `@` only its addressee, and no line that was told is still in a box at the end. These three held in every walk.
- **The fault:** a text typed to somebody and not sent, its box closed, was gone without a word once a line began a talk with them from another box. It happened in two ways:
  - from the box with nobody in it. `speak_up` put the text back in the store, and the closing of that box, or its next line, took it out again;
  - by `@` or by the pick, from another's box. This one is older than O255, and the first kind of walk never met it, since nobody there has a text waiting often enough.
- **The mend:** the store knows which text a box never showed. The lines that never went had such a mark already; a text from before a talk that a line began has it now too, and waits for the next box. "Not sent: your line waits in the chat box." still comes for a line that was sent, and not for such a text.
- **Seen on the way, as designed:** a kept text lasts 60 s (`kDraftMs`), and one who walks off is still spoken to for 2 s.
- **Checked:** 6,000 walks of each kind without a fault. Without the mend 2 of the 200 that the suite runs fail, and each of the two new cases does.

### y1.136 Every difference of two times in the code, read once: the step's time and its snapshot's told apart in four places

`2026-12-25` · FACT for the code on `wip/play8` e0e1154c, seen in its tests and not in the game · `#clocks` `#speech` `#tests` · refs: WHY§1857, QY180; `test/step-time` fe58e0aa

- **What was asked:** WHY§1857's fault was a later time taken from an earlier one with no sign to hold the answer. Every other such difference in the core, Augur, the overlay, the reader's side, the model's side, the launcher, the store and `eldennet` was read for the same.
- **Sound:** all but the core. Each goes by one clock of its own, or asks first which of the two is the later.
- **The core's cause:** a step with a snapshot goes by the snapshot's time, a few ms before the step's own, and what happens in the step is noted by the step's own. So the newest thing lies in the future for whatever comes next.
  - A kill just seen was told to the model as "a moment ago", each time, and never as having just happened (`witnessed.cpp`, by `heard_at_`).
  - A great foe's fall wasn't yet among what the speaker knew to have happened, so after a fight of over two minutes the call had nothing of what they know of that foe (`core_own.cpp:271`).
  - A call-out's box closed by a snapshot newer than its step lost the line typed in it (`callout.cpp:135`). Rare: the snapshot has to come in between.
  - The toasts' minute let a second one through (`toasts.cpp:28`). Harmless.
- **The mend:** the core's own clock, which never goes back, takes the newest of the three times: the step's, the snapshot's and its own.
- **What to keep:** a test that gives a snapshot the very time of its step can't see any of this. `Field::late` in `test_core_barks.cpp` makes it older or newer. The walk of y1.135 drives the conversation alone and can't see it either.

### y1.137 Another character loaded in the same session: nobody spoke to them unasked, for hours, if they had played for less

`2026-12-25` · FACT for the core on `wip/play8` e0e1154c, seen in its tests and not in the game · `#speech` `#memory` `#clocks` · refs: y1.136, y1.138, QY180; `test/step-time` e88d7938

- **The fault:** the pacing goes by play time, and its gap, the groups' gaps and the windows outlived the title. After a character of 100 hours, one of 1 hour got every unasked line refused as "too soon after the last one", until their own play time had passed the first one's. Talks begun by the player were never touched. Only a restart of the game helped.
  - It takes one line said unasked to the first character, and a second one with less play time. In the test the second one was asked for nothing in ten minutes, and for six lines with the mend.
- **Two more by the same cause, by reading:** the lived layer's next update of a persona waited for the first character's time (`lived_next_`); and with memory off, this session's record of who had greeted whom, and what was forgotten, was read as the second character's (`speak_seen_`, `forgot_`).
- **The mend:** a playthrough that begins empties the pacing. The record and the lived layer's counts go when the character is another than the last; the same one back from the title keeps them, and isn't greeted twice.
- **Left as it is:** Augur drops a place entered again within ten minutes, or a talk within five, by play time too (`DedupTable`). It can hold back another character's first place only where the two play times lie that close, as with two new characters made one after the other. Nothing speaks by it: the remark on a new land goes by the core's own reading of the region.
- **Left too, by reading:** an older save of the same character, put back in the same session. With memory off, who had greeted whom stands at a later play time until it is reached again; the lived layer's next update likewise. With memory on the timeline's own question comes first (MEM §9.1).
- **Seen on the way:** a character on another journey than the last one brings a `JourneyChanged` as they load. It comes before their file is open, so nothing is written by it.

### y1.138 The second character was told the first one's talk: two playthroughs in one session set against the second alone

`2026-12-25` · FACT for the core on `wip/play8` e0e1154c, seen in its tests and not in the game · `#speech` `#memory` `#tests` · refs: y1.137, QY180; `test/step-time` dee3c804

- **How it was looked for:** a trial of the core plays one character at random (talks, fights, falls, deaths, loads, sites of grace, flags), goes to the title and plays another. Then it plays the second alone, from the same seed, and sets every event, call and line of the two side by side. Whatever differs was carried over.
- **The talk:** the first talk's prompt held the other character's last lines, up to six, under "Earlier, when you last spoke with the Tarnished", and left out that they had never spoken. The core's record of the session (`log_`, `MemoryLog`) was never emptied.
  - With memory off that heading came another number of times in 13 of 40 pairs; with memory on in one of 40. There the persona's file answers, but until it has been read (as after each talk, when it is asked for anew) the record stands in.
- **The fight:** what fighters said in the last minute outlived a load and the title (`said_`). The model was told that it had been said in this fight already, and a good line was refused as a repeat, with a written one in its place.
- **The kills:** where the title came with no loading screen seen before it, the dead of the last character were counted among the next one's ("killed three nearby"). Augur clears its characters, its squads and its store of news at a loading screen, and now at the title too.
- **The mend:** the record goes when the character is another than the last, and a Forget takes the persona's part of it; the same one back from the title keeps it. The fight's lines go with all the others.
- **After it:** 240 pairs of playthroughs, half of them with memory on and half by way of a loading screen: 236 alike. The four are two seeds, each with memory on and off. In one the second character's first reading shows them dead already, which the game doesn't do. In the other it is y1.137's place entered again. Left out of the comparison: which of several written lines is drawn, how a line is asked to begin or to name the foe, and the `JourneyChanged` of y1.137.
- **On `wip/b28` ee614e9c with the three commits merged:** all 1,024 core cases pass, and 118 of 120 more pairs are alike, with the same two seeds. So what is new there (topics talked through, the feeling a talk left, the gear last seen) stays with its character.

### y1.139 The same character again, after a restart and after an older save: an empty box stood as the last talk

`2026-12-25` · FACT for the core on `wip/b28` d220d7ba, seen in its tests and not in the game · `#devkit` `#memory` `#tests` · refs: y1.138, QY183; `test/same-again` 4427a29d

- **How it was looked for:** as in y1.138, two ways of playing the same thing were set side by side: one character played on, and the same one with a restart of the game or an older save in between.
- **The fault, in ordinary play:** the chat box opened and closed without a word counted as the last talk. So the next prompt had nothing of "Earlier, when you last spoke". With memory off the model was even told that the two had never spoken.
  - The mend: the last talk is the newest in which the persona said something, in the store (`bundle`) and in the session's record (`last_lines`).
- **A rarer one:** a talk still open as the title comes with no loading screen seen before it was written down with the first stage of the persona's quest and nothing known. The flags were forgotten before the talk was closed. LIKELY rare, since the game shows a loading screen (WHY§828). They are forgotten after it now.
- **A restart changes little else:** 415 of 430 prompts were alike. The rest are places entered again within ten minutes (y1.137) and which of several lines of world knowledge is drawn. Memory's unfinished jobs go on after it.
- **An older save put back, with Forget:** facts and prompts are right. What the store cuts away begins 250 ms after the save, since the cut is the second reading's play time. Only a trial can put something into that gap.
- **Checked:** 95 store cases and 1,026 core cases pass; each new case fails on the code before.

### y1.140 The code books of the sound engine's Vorbis are Xiph's own, in the order of its source files

`2026-12-25` · FACT, reckoned entry by entry from public packages; nothing of the game read · `#devkit` `#audio` `#licences` · refs: K864, O260; 0013 §21, ER03 §4

- **Why it matters:** the engine's recordings name their code books by number and leave them out. The open decoders carry the table, and one of them says that it was extracted from the engine's kit. Their licences can't cover that.
- **What it is:** 598 entries. In the newer table every one has the values of libvorbis 1.3.7's own books (BSD), and they stand in the order of `floor_books.h` (97), `res_books_uncoupled.h` (219) and `res_books_stereo.h` (282), without a gap.
- **So** a build can make the table from Xiph's source, and nothing of the engine's is carried. `vorbis_staticbook_pack` in libvorbis writes a book into a stream's head.
- **The older table** differs in 32 of 598.
- **Not shown yet:** that the game's recordings use the newer one, or Vorbis at all. The count of 0013 §21.4 would tell.

### y1.141 The game's lines up to a choice, and behind each answer, on invented scripts

`2026-12-25` · METHOD, a trial · `#devkit` `#dialogue` `#tests` · refs: K868, O267; 0013 §20.8, y1.126; `test/next-lines` 2ef0d20a

- One question gives the lines up to the choice, the answers with their texts' numbers, and behind each the lines up to the next choice or the end. An answer that a flag keeps back is left out, and one whose flag isn't known halts the run.
- **A list begun after its question was asked is another choice.** Without that rule a talk that comes back to its list is either followed for ever or cut after the first round.
- **The branch taken needs no new reading:** the first line that starts after the choice tells it.
- In play the next line was the very next row of the talk sheet in 102 of 102 cases (Lodestar). So the script is needed for a passage's first row and for where it stops.
- Which calls and questions these are in the game's scripts is a lead until the count of 0013 §20.9.

### y1.142 Three counts over the player's own files are built, and wait for one run

`2026-12-25` · METHOD, on invented files; nothing of the game counted yet · `#devkit` `#datapiler` `#dialogue` `#audio` `#models` · refs: DP57 to DP59 (the owner: "Allow all three"), 0013 §19.4, §20.9, §21.4; `test/next-lines` 243cb483, DataPiler S131, jobs `en-0110` to `en-0112`

- **What counts:** the reader itself (`talk_count`, `voice_count`, `model_count`), handed over as one kind of record for all three (library interface 17, package devkit.23). No line's, script's, recording's or character's number
  leaves the reader's process, so nothing after it has to be trusted to leave one out.
- **How the counts are read:** a row's `what`, `of` and `n` are explained in `eldennet_devkit.h`; from 60 on they are DataPiler's own (its `counts.py`).
- **The people in `en-0110` and `en-0111`** stand in the alphabetical order of their ids: those of `leads/appearances.toml` that have a talk, and melina with the talk of the sites of grace (1000), 52 in all with 137 talks. The share
  file tells a person by the place in that list.
- **A lead that can fail:** where the voices and the models lie. A wrong one is told as an answer of its own, and the job is done all the same.
- **A pitfall:** two methods of one name in a Python class are no error, and the later one wins. The new step had the name of an old one, and a test of the new step alone found it.

### y1.143 What today's four counts say: which call speaks, how the voices are packed, how large the models are, how big a body is

`2026-12-25` · FACT, counted in the owner's own files (game 2.7.2.0, DataPiler 0.2.72); what a count can't show is marked · `#devkit` `#datapiler` `#dialogue` `#audio` `#models` · refs: y1.142; 0013 §19.4, §20.9, §21.4; jobs `en-0108`, `en-0110`, `en-0111`, `en-0112`

- **Talk scripts:** all 365 read. One kind of call speaks, the one other projects name: its number is a row of the talk sheet in 4,635 of 4,842 cases, and no other kind comes near. The list's calls and its question, the box, and the bank of calls that ask first are borne out as well.
- **Whose rows are whose:** 4,339 of 10,309 rows are named by more than one script. So a row alone doesn't say who speaks it, and the talk has to be known.
- **A voice's number in a row is no sign of a voice:** 10,308 rows have one, and 7,347 lead to a recording.
- **Voices:** 10,059 recordings, every one Vorbis, nearly all of one channel at 48 kHz. 200 of 200 tried read to the last bit with the 598 books of y1.140. 45 of our 52 people have five or more of 5 to 15 s. Azur, ensha, lusat, therolina, twin_maidens and vyke have none by this way, goldmask a few.
- **Models:** 200 of 426 opened and none failed. No piece hangs on a single joint, so a drawing at rest needs no joints.
- **How big a body is** (height and radius in metres, as the table of characters has them): iji 7.2 and 1.8; rennala 4.0 and 0.6; gurranq 3.6 and 2.5; sellen's large body 3.2 and 1.6; blaidd 2.7 and 0.4; hewg 2.4 and 0.75; alexander 2.3 and 1.4; miriel 1.1 and 0.5; boc and pidia 0.9 high.
  A distance measured from the middle of a body puts the player more than two metres off gurranq while they touch.

### y1.144 The run of a talk script stopped at the first wait of every script: they wait a part of a second

`2026-12-25` · FACT for the reader, on invented scripts built the same way; the game's own scripts wait for `en-0113` · `#devkit` `#dialogue` `#tests` · refs: y1.141, y1.143; 0013 §20.9; `test/next-lines` e71dce12

- **What happened:** in `en-0110` no script came further than its first wait, in none of the seven ways. The invented scripts had no such wait, so every test passed.
- **Why:** a wait asks how long the state has lasted and holds the answer against a number with a part behind the point. The run took such a number for one that isn't known. Time didn't pass in it either.
- **The mend:** it reckons with such numbers, and lets as much time pass as a waiting branch asks for. It also looks behind each answer of the first choice, and counts why it stops in finer steps.
- **What it teaches:** a trial on invented scripts shows that the run does what its maker thought of. The first count over the real ones is the test.

### y1.145 The steps that turn a character can be listed, with what is asked before them

`2026-12-25` · DECIDED by the owner (DataPiler DP60, "sure"); METHOD, on invented scripts · `#devkit` `#datapiler` `#dialogue` · refs: O261, Lodestar's 42; 0013 §20.10; `test/next-lines` 4c2fc748, DataPiler S132, job `en-0113`

- A job names up to ten kinds of step. The reader tells whose script each is in, its first four numbers and the kinds of question asked last before it, on every way there.
- **A state may be reached from many others,** and a machine from many calls. So "asked before" goes back only as far as the nearest state that asks something, on each way. All that lies further back would be nearly every question there is.
- **What speaks, offers an answer or sets a flag is refused twice,** by DataPiler's check of the job and by the reader. A number that is a row of the talk sheet or a text is held back, and the row says so.

### y1.146 The reader's own process tells a body's next lines: its talk from the map, the script looked for near it first

`2026-12-25` · FACT on invented files, LIKELY for the times · `#devkit` `#dialogue` · refs: O267, proposal 0018 P1; 0013 §20.11; `test/next-lines` bb68d0e7

- `Lines` is answered by `eldennet-devkit.exe`: a body or a talk's number in, rows of the talk sheet out, up to the choice and behind each answer, with the flags that it asks and wasn't told.
- **A script's map stands nowhere but in the maps' binders.** Looking near the body first keeps the first answer short. A talk that has no script costs a look at all 32,216 numbers of maps, once: LIKELY three to five seconds on the owner's PC.
- **A pitfall:** the standard library of Windows' compiler doesn't promise that a `std::map` or `std::set` moves without throwing, and GCC's does. A class that holds one can't stand in our `Expected` by itself there; behind a `unique_ptr` it can. Only clang-cl finds it.

### y1.147 A test on wip/b28 still expects the wait of one second

`2026-12-25` · FACT · `#engine` `#talk` · refs: WHY§1884; `wip/b28` 16d378db, `test_aloud.cpp`

- 16d378db lets the words wait two seconds for their voice instead of one. The case "a voice that fails or comes too late" goes on looking for the page after 1.1 s, so it fails each time on that head: 1,065 of the core's 1,066 cases pass. LIKELY it needs 1,900 ms where it has 900 (not tried).

### y1.148 Turning to the player is a step of its own in 18 of 365 talk scripts; D's turn is an animation picked by an angle

`2026-12-25` · FACT, read in the owner's own files (game 2.7.2.0, DataPiler 0.2.73); that the animations turn the body is FACT for D alone, seen in play · `#devkit` `#datapiler` `#dialogue` `#animation` · refs: O261, y1.145; 0013 §20.10; job `en-0113`, DataPiler DP60, DP61

- **The turning step** is in 28 places, always towards the player. Of our people Boc, the jar-bairn, Melina, Miriel and Rennala have it.
- **D's two scripts ask for an angle and play one of two animations.** No other step that was listed has that question before it.
- **Looking at the player** is in 316 of 365 scripts, with its end: a turned head is what the game gives everybody.
- **For EldenNet:** a body's own turn can't come from the talk scripts for most people, as they have none. It has to be a step of EldenNet's own (O261), with the game's animation where there is one.
- What the angle is held against isn't told yet: DP61.

### y1.149 The run of a talk script stopped a second time: numbers a machine keeps, and a machine still at work

`2026-12-25` · FACT for the count; the four causes are LIKELY until `en-0114` counts again · `#devkit` `#dialogue` `#tests` · refs: y1.144; 0013 §20.9; `test/voice-sample` fc24f035

- **What happened:** in `en-0113` 305 of 365 scripts stopped at something unknown and none reached a line. The reader didn't say at what.
- **What was wrong in the run:** the eight numbers that a machine keeps were forgotten at the end of each state; a machine still at work was "unknown" instead of "not yet"; reckoning with a clock lost the clock; conditions held against each other gave nothing.
- **What it teaches:** every "unknown" needs its cause from the first day. Two runs on the owner's PC told that it stops and not why.

### y1.150 A person's recordings need two questions, as the talk sheet and the talk scripts are in two places

`2026-12-25` · METHOD, on invented files · `#devkit` `#voices` `#engine` · refs: K864, K887, K905; 0013 §21.6; `test/voice-sample` 9b87d3cd

- The game holds the sheet in memory, the reader opens the scripts. So the reader first names the rows as runs, the game reads the voices' numbers of those alone, and the reader then answers with the sound.
- A first form with one question sent the whole sheet, some 124 KB a time, and the limit of a message had to grow for it. It went back to 128 KiB.

### y1.151 In the game's folder, two things take EldenNet for something else

`2026-12-25` · FACT, read in the code; the launcher's half is LIKELY, not tried on Windows · `#datapiler` `#launcher` `#install` · refs: O269, K909; DataPiler S133

- **DataPiler took any program that runs from the game's folder for the running game,** so with EldenNet's launcher there no job would ever start. Mended for its next version: `EldenNet.exe` there and the folder `EldenNet` don't count.
- **Windows looks for a program's libraries beside the program first,** and in the game's folder other mods lay theirs under Windows' own names (`dxgi.dll`, `version.dll`, `winhttp.dll`). The launcher asks for `IPHLPAPI.DLL` by name, and for more while it runs.
  A link option (`/DEPENDENTLOADFLAG:0x800`) and one call at the start keep it to Windows' own folder.
- **The reader isn't touched:** it takes pairs of `.bhd` and `.bdt` alone, so nothing of ours in that folder may have the ending `.bhd`.

### y1.152 What a script asks before a step is told with its direction, its "or" and the ways that weren't taken

`2026-12-25` · DECIDED (the owner, DP61: "Allow turn questions"); METHOD, on invented scripts · `#devkit` `#datapiler` `#dialogue` · refs: O261, y1.148; 0013 §20.12; `test/turn-questions`, DataPiler S134

- `en-0113` told which kinds of question come before a turn and not what they are held against, so D's two animations had no side.
- **Three things a plain list of questions gets wrong:** a script that asks for the opposite (the direction has to be turned round), an "or" (each of its questions may be the one that isn't so), and a way that was tried first and not taken (the next one holds
  only because that one didn't). Each question says which of them it is.
- **0 and 1 are never held back.** Both are LIKELY rows or texts somewhere, and a yes or a no is what most questions are held against.
- A check in the fuzz target was wrong and not the reader: it took two scripts of one person for two people.

### y1.153 Everybody's recordings can be found without the talk sheet, by two leads that a count has to prove

`2026-12-25` · LIKELY; METHOD · `#devkit` `#datapiler` `#voices` · refs: O270, y1.39, y1.143; 0013 §21.7; `test/turn-questions`, DataPiler DP62

- The voices' banks name an event after the voice's number, so a list of numbers is enough to find every recording. **The texts of the talk tables are such a list,** which the reader opens itself: LIKELY a line's voice has its text's number (9,216 rows of the sheet with a voice, 9,490 with a text).
- **The banks' 18,464 events are LIKELY 9,232 voices,** each with one event that plays and one that stops, and not twice as many lines as the sheet has (I had told Engine so in QY196). Half of the events is 16 more than the sheet's rows with a voice.
- **The first three digits of a line's number are LIKELY its speaker's,** as they are a talk's. Four pairs of our people share them, and Melina's talk has the number 1000. A fourth digit parts two of the pairs (Seluvis and Pidia, D and Devin); the other two share even a talk (310006000, 318006000). But one person's talks can differ in it too: Sellen's have 0 to 5 there.
- A lead that fails leaves somebody without recordings or without a name. It never gives them another's words, for the text and the voice are looked up by the same number.
- *Later (2026-12-26, `en-0116`):* both leads hold (y1.154). But a fourth digit parts nobody: Pidia's and Devin's lines don't begin with the four digits of their talks. What I wrote above and told Engine in QY198 was wrong there; their scripts part them.

### y1.154 The texts lead to nearly every recording of the game itself, and to hardly any of the expansion's

`2026-12-26` · FACT (counts, `en-0116`, game 2.7.2.0); LIKELY for the names · `#devkit` `#datapiler` `#voices` · refs: O270, K942, y1.153; 0013 §21.8; DataPiler DP62, DP63, S136

- **A line's text and its voice have the same number** in 9,977 of 10,307 rows of the talk sheet, and the voice is ten times the row's number in 8,885. The texts lead to 6,796 of the sheet's 6,924 voices with a recording, in five seconds, without the sheet.
- **60 speakers, 7,126 recordings,** 4,948 of them longer than 3 s and shorter than 10. Six of our people have none: azur, ensha, lusat, therolina, the twin maidens, vyke.
- **The expansion's 1,790 texts lead to 60 voices,** though its archive has 1,651 recordings that can be read. LIKELY its sounds are named another way.
- **A name can be found from its hash** when many names share a beginning and their digits are known: the hash is undone letter by letter from the end, and the right beginning is the value that most pairs agree upon. Numbers that follow one another give a second value nearly as many, so what counts is how far the best lies
  above chance, and not above the second.

### y1.155 The game turns somebody first, waits for the end of the turn, and only then lets them move

`2026-12-26` · FACT (read in the scripts, `en-0114`); LIKELY for what the numbers mean · `#devkit` `#datapiler` `#dialogue` · refs: O261, y1.148, y1.152; 0013 §20.12; Lodestar 60, QY199

- After the turn towards the player the scripts of Boc and the bairn wait until question 107 says 1 and question 102 is above 1, and then play an animation. **So 107 LIKELY says that a turn is done.**
- D plays one of two animations by the angle to the player, below 120 or not; Alexander, Fia and Seluvis have such a bound too (110, 90, 15). It LIKELY counts from 0 to 180 without a side.
- **The heights of fifteen bodies** (`en-0115`) agree with the running game's for fourteen. For people of the common body the row's height isn't the body's: it says more than two metres, and the body has 1.5 (Lodestar's finding, in Engine from c23ce388).

**Later (2026-12-26, Lodestar 49, seen in play):** the step without an animation turned none of the three it was tried on. Miriel, Rennala and Boc were taken through the talks that give it, the player right behind them or at their side, and their heading never changed. The order itself can't be seen, only that the talks went that way. So the step isn't to be called a turn of the body where it names no animation (17 of its 28 places); in the other 11 it names one, which speaks for a turn that needs an animation with it, and proves nothing.

### y1.156 A search that changes one answer at a time can't find two that lead on only together

`2026-12-26` · FACT for the counts (`en-0114`); LIKELY for the cause; METHOD · `#devkit` `#dialogue` · refs: O256, O267, y1.126, y1.145; 0013 §20.9; DataPiler S137

- Nothing unknown is left in the run through the talk scripts, and still none of the 365 comes to a line, or even to where the talk's key is asked for, which 352 of them have.
- **The measure was wrong too:** "goes on asking" was taken for progress. A script that waits at the key asks nothing more, and that is where somebody idle should be. Now coming to the key counts first.
- The count now says what the scripts ask where they stop. The two counts before it said only that they stopped, which cost a run each.

### y1.157 Two who share a voice's number are told apart by the script that says the line

`2026-12-26` · LIKELY (until `en-0117` has counted it); METHOD · `#devkit` `#voices` `#dialogue` · refs: O270, K942, K944, y1.153, y1.154; 0013 §21.9; `test/whose-line` d46d19bd2

- The reader has no talk sheet, but a script names rows, and a voice is ten times its row's number in most cases. So the script leads to the voices, and the bodies that have the script lead to the characters.
- **It parts Seluvis from Pidia and D from Devin, whose talks are different.** Irina and Hyetta share a talk, as Yura and Shabriri do: a line of that talk has the rows of both.
- **The same way ties a talk that has no body to its speaker,** by the lines that it says and not by its own number. Melina's is the one we need.
- A line that no script is known to say has no rows and stays with everybody of its number. Leaving it open costs a sentence on the page; guessing would give somebody another's voice.
- *Later (2026-12-26, `en-0117`):* it holds, FACT for the counts: the scripts and the talk sheet agree in 12,970 of 13,210 pairs. Seluvis and Pidia, D and Devin share no line. Irina and Hyetta share all 154 of theirs, so nothing parts them (y1.158).

### y1.158 The name of the expansion's sounds is found in the player's files each time, and never written down

`2026-12-26` · FACT (counts, `en-0117`, game 2.7.2.0); LIKELY for how many recordings it brings; METHOD · `#devkit` `#datapiler` `#voices` · refs: O270, y1.154, y1.157; 0013 §21.10; DataPiler DP63; `test/expansion-voices` cb6687bb0

- **The expansion's lines have numbers of ten digits, and their sounds' names another beginning.** 471 of 513 numbers agree upon it. The letters of it are unknown, and the reader does without: it takes the digits off the hashes in the player's own files and keeps what the most agree upon.
- **A wrong beginning can do as well as the right one.** The hash multiplies and then changes the lowest bits, so two numbers that differ in one digit leave nearly the same rest. Where every line has a neighbour with a sound, a wrong beginning leads each to its neighbour's: 60 of 60 in a trial. The test therefore isn't how many
  agree, but how far behind the next one is.
- **The tables have seven times as many numbers as words.** Held against all of them, the right beginning gets one in eight, and a rule of "at least half" would have thrown it away. My own test showed it, because it was made with the game's proportions.

### y1.159 The talk scripts wait for flags, and only a running game has them

`2026-12-26` · FACT (counts, `en-0117`, game 2.7.2.0); LIKELY for what they wait for · `#devkit` `#datapiler` `#talk` · refs: O267, y1.152; 0013 §20.9; proposal 0018 (P1)

- **No script comes to the talk's key in a run from the files,** with answers tried alone or together, in seven ways of the flags. 342 of 365 stay in a state that asks for a flag.
- **An answer found by "the scripts ask on after it" can be the wrong one.** 27 got the 1 because more was asked after it; what was asked was how to get back from it. An answer is idle when the work goes on under it, and a machine's caller tells that: it leaves when the answer changes.
- **Rejected: a search for each script's own flags,** and one more count on the owner's PC. It would tell that a way exists, not that the game goes it. The trial in play tells that, and costs no run of its own.

### y1.160 The great fights' turn costs the reader 42 copies a reading, and showed that a remembered node can lose its place

`2026-12-26` · FACT (measured in `tests/seam`, a tree as large as the game's); LIKELY for 26 of the 27 marks · `#devkit` `#combat` `#speed` · refs: K875.3, y1.134; 0013 §22.5; `test/turned` a92293a5d

- **27 flags in 21 new groups** (a group is a thousand numbers): 68 groups before, 89 now. A reading with the flags takes 309 copies where it took 267. The first after a load takes 1,319 where it took 1,041, or 1,527 with 48 characters near.
- **The reader remembered a group's node in one of four places, and two of the 89 found all four taken.** Each pushed another out and was looked for from the root in every reading, at some twelve copies: 333 where 309 are enough. Nothing failed but the test's own measure of the cost. It tries sixteen places now, which costs no copy.
- **What to watch when content adds flags: the number of groups, not of flags.** A flag in a group that is read already costs nothing. In a trial with invented groups beside ours, sixteen tries missed none at 114 groups, and one or more in three trials of ten at 168. A miss costs copies, never a wrong flag.
- **The pilots' test catalogue has no `turn.` entry,** so the test through the core runs on the shipped content. The overrides replace the file whole, and 12 other aliases were missing there before.

### y1.161 The voice samples read against the counts of the real game: whoever has no name must not hold up the queue

`2026-12-26` · FACT (read in wip/b28 23aa88d78, two of three shown by a failing test) · `#devkit` `#voices` `#pages` · refs: O270, K953, K957; y1.32, y1.158; `test/samples-names`

- **A queue that always begins at the first one still open stops for good when enough of them can never be closed.** The names of those EldenNet doesn't speak for were asked for sixteen at a time. The game has none for 119 of the 417 rows that can talk. "Not known yet" and "known to have none" need to be two answers.
- **What was chosen and what is there are two facts.** The choice was kept at once and the sound came seconds later. A start in between took the old file for the new recording. The kept file now says which recording the file is of.
- **A button that promises another try must reach the part that gave up.** "Look again" reset the page's list, and the reader's own "no more starts" stayed for the session.
- **How it was found:** by holding each limit in the code (sixteen, four, three) against a number counted in the real game. The tests' invented game has five speakers, and only one of them needs a name.

### y1.162 The models viewer is built, and a change to the invented game has to run every case that opens it

`2026-12-26` · FACT (built and tested on invented models); LIKELY for people in armour; METHOD · `#devkit` `#pages` `#models` · refs: O78, S7.12.k, S17.3.i, K970, WHY§1779, WHY§1948; 0013 §19.7; `test/models-page`

- **A picture goes to the page, a shape never does.** The reader draws one tile at a time on the square that the icons already use, so the page needed nothing new from GraceUI.
- **A turn is a new view of the model that the reader still has.** Only tiles are asked for. A press is counted from what the player will see next (asked for, being read, or shown, in this order), or a quick second
  press is lost and a turn during a long read goes back to the last number.
- **The invented game is shared:** by the reader's own test, and by four cases in the stand-in game (the recordings, the voice samples, the reader as the DLL runs it, the page). My version 5 (f0cddbdf5) changed it and ran the
  reader's own test alone; the page's case failed later, in the whole suites of another branch. Whoever changes it runs all that open it. Three of the four need GraceUI, so here
  only two could run; whoever has it runs the rest.
- **A command is scarce.** GraceUI takes 24 sensitive ones from a space, and the closed game's pages have 23 now. The build refuses a twenty-fifth, but not the last free one.
- **Known people are not in this viewer (LIKELY).** Many share one body and get their armour from other files. A picture of a person for a journey's step (S17.3.i) would need the armour put on first.

### y1.163 A talk read again after an answer needs the flags it began with, and both sides of a seam have to say from where a list counts

`2026-12-26` · FACT (read in feat/support 47be42fcf, shown by failing tests); LIKELY for how often the game's talks do so · `#devkit` `#dialogue` · refs: O267, 0018 §3, y1.126, y1.145, y1.156; 0013 §20.14; `test/talk-flags`

- **The run through a talk's script begins at the talk's beginning, each time.** So it needs the flags of then. They were read anew after each answer, when the greeting had set that the two have met, and the run took the road of somebody who comes again.
- **The reader told the lines from the beginning, and the core took them for those behind the answer.** The core's comment, its tests and the stand-in game's file all had the second. The reader's comment said only "in order".
- **Why no test found it:** each side was tested against a stand-in of the other, made from what its own author believed. A stand-in has to do what the other side does. The new one runs a small script from its beginning, sets a flag as it greets, and fails with either fault.
- **Two ways to say the same thing are worth a check against each other.** The run now tells itself where the last answer was asked for, and the older code reckoned that place from the run without an answer. The fuzz target held one against the other, and in a minute found a line that the older way had left out.
- **"Nothing was named" has a second cause now:** `elsewhere`, a run that never came to the choice that the player answered.

### y1.164 The reader found the expansion's names by itself in the owner's game

`2026-12-26` · FACT for the counts (prealpha.12's log, K989); LIKELY for whose they are · `#devkit` `#voices` · refs: O270, y1.154, y1.158; 0013 §21.10

- **96 speakers, none of them unread,** where the count without the expansion's names had 60 (`en-0116`). The log is from the owner's copy with other mods. LIKELY the 36 are the expansion's people, whose numbers have one digit more.
- The number of recordings isn't known yet: some 1,590 lines more are to be expected.

### y1.165 Colours for the models viewer: a count comes before the drawing

`2026-12-26` · METHOD; LIKELY for each step of the way · `#devkit` `#models` `#datapiler` · refs: S7.12.k, DP64, WHY§1779; 0013 §19.8; `test/model-colours`

- **The owner asked for the game's own colours** ("Add colours") when they had seen the viewer's first picture, an invented figure in grey.
- **A model holds no colours.** A piece names a material, the material's file names pictures, and these lie in packs elsewhere: four steps, each known from other projects' notes alone. If one is wrong the viewer shows grey and doesn't say why. The count follows
  every piece and says at which step it stops, so one run finds the wrong one.
- **The path in a material's file is the makers' own** and leads to no file of the player's. What can be used of it is whose the picture is (a character's, the bodies', an asset's) and the last part, its name in a pack.
- **The Windows library's `std::map` may throw when it is moved,** and our `Expected` takes nothing that may. GCC's doesn't, so only clang-cl refused it. A count with maps in it is handed over by its place.

### y1.166 The way from a model's piece to its colours holds: 2,774 of 2,835 pieces get there

`2026-12-26` · FACT for the files of game 2.7.2.0; LIKELY for the cut-out and the layers · `#devkit` `#models` `#datapiler` · refs: S7.12.k, DP64, y1.165; `en-0119`; 0013 §19.8

- **All four steps were right at the first run:** a piece's material, the material's file by its bare name, its first picture of colours, and the pack by the picture's bare name. 61 pieces stop, 46 of them because their material has no such picture or leaves it open, and 15, of one
  character, because no pack has theirs.
- **Three packs are enough for nearly all:** the character's own, another character's, and the one that bodies share. Nothing lay beside the model, and nothing in low quality alone.
- **Cheap:** 29 ms for a character on the owner's PC with its packs and every picture unpacked, 71 MiB for the largest.
- **418 of 1,255 pictures have clear parts,** 145 more than half clear.

### y1.167 The helpers at Radahn's fight: what their marks say, and what lets each be called

`2026-12-26` · FACT for the scripts of game 2.7.2.0; LIKELY for the meanings · `#devkit` `#quests` `#combat` · refs: y1.133, Lodestar's 45 to 47; `en-0118`

- **1252382180 + the helper: on his way, in or out.** One event, 1252382200, sets it while his sign isn't up, the fight isn't won and he may be called. After the win 1252382520 and 1252382600 set it for whoever was called. That is what Lodestar saw: six seconds before
  an arrival, and as `patches` went home. It never says "fallen": no script sets a mark for that.
- **1252382190 + the helper: he is called.** 1252382280 sets it with his sign, the fight not won; the two events after the win set it with the other. So for "who fights beside the Tarnished" the sign's flag and the fight's mark (1052382805) say all, and neither of these two is needed.
- **`lionel` is the helper 6,** by the scripts and no longer by the pattern alone. The signs, 0 to 9, on which each can be called:

  | Helper | Signs | May be called when |
  |---|---|---|
  | 0 `jerren` | 0, 1, 2, 3, 5, 6 | 1252382890 stands |
  | 1 `blaidd` | 1, 2, 3, 5, 7, 9 | 1051369359, set by the shared event 3619, which asks more than eight flags: not told |
  | 2 `alexander` | 0, 2, 8 | 1051369259, set by the shared event 3679 with 9410, 3660, and 3665 or 3666 |
  | 3 Tragoth | 2, 4, 5, 6, 7, 9 | 1052389200, set by an event that asks no flag |
  | 4 Okina | 1, 4, 5, 6, 8 | always |
  | 5 Therolina | 1, 2, 3, 5, 6 | always |
  | 6 `lionel` | 0, 1, 4, 6, 7, 9 | always |
  | 7 `patches` | 2, 5, 6, 9 | 1052389250, set with 31009206 while 3681 and 3683 are clear |

  So `patches` comes only for a player who has 31009206, by its number a mark of the cave `m31_00`, and with whom he isn't at odds.
- **1252382890 and 1252382895** are set by one event, 1252382820, while the fight isn't won. No script that I asked about reads 895.
- **1051362739 needs 9410, 9412 clear, and `blaidd` at any place from 3605 to 3610.** So he is at the castle for whoever prepared the festival, wherever the player last saw him.
- **3618 isn't the festival's film.** Six events set it, four of them on maps far from the castle, and nearly all have to do with `blaidd`: the wood (from 3605), the castle (from 3605 to 3610), `ranni`'s rise. LIKELY it says that his business moves on now, and the film is only where Lodestar met it.
- **What opens the festival after `jerren`'s word (1051362702):** in the shared event 3040 any one of 9410, 3063, 1034499224 (`iji` told) and 1044369223 (`sellen` told), with 9411, 9412 and 9413 clear.
  **So 3063 LIKELY is `reached.altus`,** no longer SPECULATION (y1.96, y1.98): five marks of one form stand for lands reached, and players' guides, a lead only, say that the festival also begins once the player has reached the Altus Plateau. Lodestar would see it come on at the plateau's first grace.

### y1.168 The models viewer draws in the game's own colours

`2026-12-26` · METHOD · `#devkit` · refs: y1.164 to y1.166; 0013 §19.8; O78 (the owner: "Add colours")

- **A picture of 16 million pixels is unpacked a patch at a time,** 64 by 64 pixels where the drawing looks, and from its smaller copies when the model is seen from afar. So a view of a whole model with fourteen such pictures unpacks 5 MiB, not 900.
- **Smooth light needs no directions from the file.** The triangles that meet at a corner give it, by their size and within 60 degrees: 39 ms for the game's largest number of triangles. What the file says of directions stays unread.
- **"Clear" is LIKELY a cut-out, but not everywhere:** 145 of 1,255 pictures are more than half clear. So a piece that its picture would make vanish is drawn whole.
- **An invented file has to be as large as the game's own.** The reader's usual bound for a file is 64 MiB, and the base game's materials take 74 (`en-0119`). With small invented files every test passed, and in the game every character would have stayed grey. The size stood in the count's answer; the invented binder has that size now, packed and plain, and the tests failed until two bounds were mended: the one for what comes out of a file, and the one for what an archive stores.
- **In a left-handed world +x lies to the left for whoever looks from +z.** A test that expects it to the right finds every picture mirrored, and the drawing is right all the same.

### y1.169 Which of EldenNet's people have a model of their own: 17 of the 43 that were asked for

`2026-12-26` · FACT for the placement files of game 2.7.2.0 · `#devkit` `#identity` · refs: `en-0050`, `en-0051`, `en-0054`; 0013 §19.9

- **Their own model:** `kale` 3200, `boc` 4110, `alexander` 4490, `jar_bairn` 4491, `blaidd` 2010, `gostoc` 3665, `melina` 2180, `ranni` 2050, `sellen` 3730, `hewg` 3451, `enia` 2170, `iji` 4604, `miriel` 6091, `rya` 3950, `latenna` 3170, `albus` 3670, `gurranq` 2110. These are the numbers to type on Tools › Game models. `boc`, `sellen` and `rya` have other bodies too, on the human one.
- **The shared human body, number 0, and nothing else:** the other 26, `patches`, `fia`, `gideon_ofnir`, `millicent`, `varre` and `roderika` among them. For them the model says nothing of who they are, and armour, face and hair would have to be added (0013 §19.9).
- **A row below 100 million, divided by 10,000, is the model's number:** so in 224 cases, and four rows stand on another body too or instead (10000000, 10001000, 10003000, 90010000). Every row from 500 million on stands on the human body, or on 100 or 1000, LIKELY bodies that nobody sees. So the row of a creature tells its model without a placement.

**Later (2026-12-26):** by that rule the verified rows of our identity files name 24 people and 29 numbers, and Tools › Game models lists 19 of them by name, with 23 numbers (0013 §19.8). The other five are left out on purpose: `rya`, `sellen` and `boc` have a row on the human body too, and which body comes first isn't in the files, so the model beside the name could give away what they turn out to be (Engine Support found it in my first version, which had checked the names alone); `albus` and `pidia` share one. Besides those above: `kale` 3202, `boc` 5710, `hewg` 6291 and `latenna` 6210 have a second one, and `rennala` 2030 and 2031, `lusat` 3720, `goldmask` 3666, `azur` 3710, `tanith_knight` 2500, `phillia` 3171 and `pidia` 3670, the one that `albus` has, are their own. LIKELY for each until the page has shown it: a number is reckoned, and only the owner's look says whether a model lies under it.

### y1.170 A build whose version has a word the launcher doesn't know can't be taken out by its own window

`2026-12-26` · FACT · `#devkit` `#launcher` `#tests` · refs: `src/en-launcher/src/eldennet_install.cpp` (`kWords`, `read_version`), case `launcher-window-removes`

- `compare_versions` knows six words (spike, lodestar, prealpha, alpha, beta, rc). With any other, such as `0.1.0-devkit.12`, it answers nothing even for two equal versions. The window then takes the EldenNet that it has just put there for something else of that name, and its card has no Remove.
- No package of the owner's has such a label. It showed in the whole suites of a tree configured for the devkit's packages: `launcher-window-removes` failed each time, and passed on the same sources labelled `0.1.0-prealpha.13`.
- So a tree that runs the launcher's cases needs a label with one of the six words.

### y1.171 EldenNet's own texts are held against the game's by the Devkit page, so the check needs no package and no run of its own

`2026-12-26` · FACT (what was built and measured), METHOD · `#devkit` `#content` `#tests` · refs: WHY§1912, MEM§5.6, S15.1.c; 0013 §23; `test/own-words`

- `devkit words` had waited for a run of the owner's PC. The dashboard's reader makes the comparison itself now, with the shipped content built into its program, and Tools › Devkit shows the places: our file, line, word, how many words on end, in how many of the game's texts. The log says the same, so the first answer comes
  with an ordinary pack of logs.
- An invented game of the real one's size takes 0.4 s (130,000 texts, 20 MB, 246,000 words of ours) and 145 MB of the reader's 1 GiB.
- **A check that needs a run of its own waits; one that sits on a page that is opened anyway doesn't.** Worth asking of each command of the devkit that the owner would have to run.
- The seeds of the messages' fuzz target carried an old version number since version 9, so three of them were refused at their first field. They are written by a script now that checks what it replaces.

### y1.172 A count that was given its files by another hand proved nothing about the way the reader itself finds them: Melina's voice

`2026-12-26` · FACT (Engine's finding in the owner's log of prealpha.13, K1030), METHOD · `#devkit` `#voices` `#method` · refs: 0013 §17.7, §21.7, §21.10; `devkit/src/talk_scripts.cpp`; `en-0090`, `en-0117`

- `en-0117` told 41 lines of Melina's by her script, talk 1000, so she was taken for settled. In EldenNet she had no voice. Her talk stands in the one file of talks that belongs to no map. DataPiler gives the count its files by number and had been taught that one (its S129); the dashboard's reader makes
  its own list, from the maps alone, and nobody had taught it.
- That file had been found on 2026-12-24, two days before the count, and the invented game had no such file, so no test could fail. Engine has mended the reader and given the invented game one.
- **Where a count and the thing that is to be built on it find their files by two different ways, the count says nothing about the second.** Either the two share the list, or the invented game holds each kind of file that the real one was found to have.

**Later (2026-12-26, K1033.4):** Engine's mend 368528f0 read, and it is sound: 14,799 more numbers, after all of the maps', so nothing that lies with a map is found later than before. Does it open that file for somebody who shouldn't have it, now that the game's next lines (O267) are told from a person's script? No: the
reader takes the number of the talk from where the person's body is placed, and of the 543 placed bodies whose row has a name none has a talk number below 100,000,000 (`en-0050`). The five rows that have such a number are fixtures (y1.33, `en-0054`), and no profile is bound to them. The other way round it means that what Melina says at a grace isn't told
ahead: the one body of hers that is placed has no talk number (11000730), and the graces' talk is a fixture's, for whom EldenNet doesn't speak. The bodies that `voice_rows` names for eight great foes are those of y1.107.

### y1.173 96 speakers and 9,405 recordings: the log counts what two of ours share twice

`2026-12-26` · FACT for the counts and for the 96, LIKELY for the split · `#devkit` `#voices` · refs: K1030; `en-0111`, `en-0116`, `en-0117`; 0013 §21.10

- `samples_found speakers=100 recordings=9405` and `recordings what=who people=96` are the same people: four keys are shared by two of ours each (Seluvis and Pidia, Irina and Hyetta, Yura and Shabriri, D and Devin), and the first line adds up what each of ours has. `unsure=8` is those eight.
- Their lines are some 630, so LIKELY some 8,770 recordings are different ones: 7,126 of the game itself and some 1,650 of the expansion, where 1,590 had been expected and 1,651 can be read at most.

### y1.174 What puts another folder right at its next start was never asked to put its own right

`2026-12-26` · FACT (tried on invented files, and in the packed program under Wine) · `#launcher` `#updates` `#method` · refs: S15.3.e, proposal 0021 §4, §5; QY220; `test/update-mends`; `src/en-launcher/src/{eldennet_install,release_folder,update}.cpp`

- An independent read of the launcher's updates on wip/b29. The zip's reader held: nothing found that writes outside the folder it unpacks into, or that takes a file its list doesn't name.
- **An exchange that is cut short was finished or taken back for a copy of the game alone.** `install_eldennet` leaves "its own folder" at its first line, before it looks for what a stop left behind. An update exchanges just that folder. After a stop between its two renames there was no folder `EldenNet` beside `EldenNet.exe`, no copy could be served, and the Updates page refused as well.
- **A download with the new folder and the old program was put into copies half way:** the folder was exchanged first, and only then was the program found to be another than the list names. A player gets such a download by unpacking a zip over the old folder while EldenNet's window is open, for Windows can't overwrite a program that runs.
- The words after an update passed over a GraceUI that had to stay, and a file that nobody had held against GitHub's list was called newer without a word on whose it is.
- **A test of "the next start puts it right" has to begin at the program's start, not at the function that does it.** The one there called the function for a copy of the game, and passed.
- **Whose folder it is decides what may be replaced (K1033).** A copy of the game may hold a GraceUI that another mod needs, so an older or a newer kind stays there. In the launcher's own folder nobody else uses it, so the one that came with the update goes in over whatever lies there, a link apart.

### y1.175 A wait that was timed at 8 m says nothing when it is counted from 25: the game's own greeting came just as ours began

`2026-12-26` · FACT for the arithmetic and the trial on `ApproachWatch`, LIKELY for play (one round of the game timed the line, WHY§1745) · `#engine` `#talk` `#method` · refs: DESIGN§8.9 rule 2, WHY§1721, WHY§1745, WHY§1988; `src/en-core/src/schedule/approach.cpp`; QY222, K1037

- A line said unasked waits until the Tarnished has been with a person for 5 s with nothing of the game's own said. The 5 s were chosen because the game's line begins 2 s after the Tarnished has come within 8 m. "With a person" is `range.talk_m`, and that went from 8 m to 25 m on 2026-12-26, for good reasons of its own (WHY§1988). So the 5 s begin 17 m before the place that the 2 s are counted from.
- At 5 m/s they are over as the Tarnished arrives, and the game's line begins 0.4 s later and takes ours down. In the last 2 s before the game's line ours was free to begin for 2.0 s at 2 and 3 m/s, for 1.25 s at 4 m/s and for 0.4 s at 5 m/s; from 6 m/s on it wasn't.
- **What is built (Engine's choice, K1037; `test/game-first` cafdc2d4, for prealpha.14):** beyond 10 m nothing is waited for but the end of what the game is saying, and 5 s more, so a greeting comes from afar as soon as it is ready, at a run too. The wait begins as the Tarnished comes within 10 m, and again within 8 m. At every pace from 1 to 12 m/s at least 2 s lie between the last moment that ours could begin and the game's line. The price: from somebody who has a greeting of the game's own, ours now comes first.
- **When a distance changes, look for the times that were measured from it.** Each of the two numbers was right, and nothing in the code said that one leaned on the other. The mend gives the 8 m a name of their own beside the 5 s.

### y1.176 A long greeting at a run is still cut off by the game's own, and the reader could tell beforehand for whom

`2026-12-26` · FACT for the arithmetic, SPECULATION for the way out until a log from play has shown that the run reaches the game's lines · `#engine` `#talk` `#devkit` · refs: y1.175, K1037, WHY§1745; 0013 §20.9, §20.13; `devkit/tests/test_next.cpp`

- With y1.175's rule a greeting that begins D metres away has (D − 8) / pace + 2 seconds until the game's own line, if there is one: at 5 m/s 2.4 s from 10 m, 3.4 s from 15 m and 4.4 s from 20 m. A line said unasked may have 20 words, LIKELY some 8 s aloud. So where the game has a line for this visit (a first meeting, a turn of the quest), a long greeting of ours is cut off in the middle, and the game's follows.
- Whether the game has one is what `approach` in the characters' files was to say, and no stage is recorded.
- **The reader can already be asked, with no change:** the question `lines` with the talk's key answered as not pressed (`known = {56: 0}`; a test has it so) gives what the script says to somebody who only stands near. Lines there: the game speaks first, so ours waits, at any distance. None, and the run waits at the key: ours need not wait at all, near by either.
- It hangs on the same proof as O267's first step: that the run gets to the game's lines with the flags of a real game. The files couldn't show that (0013 §20.9), and the first log of a talk will. Until then the wait stays as y1.175 has it.

### y1.177 The launcher's daily look lost its answer for whoever pressed Launch at once, and asked where the tick couldn't be read

`2026-12-26` · FACT (a case in the stand-in game fails without the mend and passes with it) · `#launcher` `#tests` · refs: O274, WHY§1999, wip/b30 0c66dcc1, `test/daily-look` 490a8e73; cases `launcher-window-looks-late`, `launcher-window-looks-beside`

- **The answer was dropped.** The day is noted before GitHub is asked, and the answer was taken only while the window waited for the player. Whoever pressed Launch before it came lost it, and nobody asked again that day. A player who always starts the game quickly, on a slow line or behind a proxy that Windows has to look for, would never have been told of a new version. It is now taken once the game has ended and kept for the next window.
- **A file that can't be read counted as a yes.** With one letter wrong in `launcher.toml` the defaults are used, and the default is to look. So GitHub was asked though the player may have turned that off, and the day's note wrote the defaults over the file, with the copies' starters gone. Now nobody is asked then, and opening the window leaves such a file alone.
- **A look that failed took away the mark** of a newer version that an earlier look had found. An answer that didn't come changes nothing now.
- The whole suites at 591fd83c (prealpha.14's launcher): clang-cl 215 of 217, GCC 129 of 129, MinGW 99 of 100. What failed: one old case of the overlay's in both Windows builds (the count of typefaces), and the loader's case with its known race, which passed on wip/b30.

### y1.178 The pick read the last line of an empty list: Rennala, calm, asked of somebody by their looks

`2026-12-26` · FACT (a case that crashes without the mend; the shipped texts at the defaults end with a SIGSEGV) · `#library` `#talk` `#tests` · refs: B142, 55049aed, proposal 0010 §2.2, `test/looks-room` b6a03f77

- **What.** Since B142 the last of a full turn's lines gives way to somebody whose looks a question tells. Where the speaker's standing lines alone fill `knowledge.lines`, there is no such line, and the code read it all the same. In no package that has gone out: prealpha.14 doesn't hold B142.
- **Who.** Rennala once she has fallen: six lines she knows and four later truths, ten of the default ten. Asked with three looks of each of the 147 library lines that have them, ten questions find somebody for her, and each would end the process. Aureliette has five standing and is told of nobody by looks; at the four test states looked at nobody else has four or more, the setting's least.
- **What stays.** With ten of ten taken, a turn of hers holds nothing that a question names. That is for Lore: fewer standing lines, or some joined.
- **For later reading.** A bound that was only ever a `resize` became a look at an element. Where a list is cut to a room, the room can be nought.

### y1.179 The asked deed: what GCC takes and clang-cl refuses, and the signs held against 1,900 lines

`2026-12-26` · FACT (compiled by clang-cl; the lines run through the function) · `#talk` `#build` `#tests` · refs: B148, dca8252f, `test/deed-windows` 3b403ab6

- **Three things that only the Windows build shows**, all in one commit that passed on Linux: `const auto*` for the iterator that `std::find_if` gives out of a `std::array` (a pointer with GCC's library, a class with MSVC's); `std::find` of a `std::string_view` in a json list (its `==` is ambiguous there); a doctest `CHECK` that prints a `std::string_view` without `<ostream>`. A core file goes through clang-cl before it is pushed, or the package's build finds it.
- **The signs.** Of the 1,610 different lines that the Tarnished says in tests/, 34 are taken for a request, and all 34 are one. Of some 290 made to trip them, about 20 fall wrong: "Take my hand." is read as an asking to be healed, "Give me back my sword." as one for a gift. Two signs could never match, since a line that begins with "why" or "how" is dropped before them. Told to Lore (86).

### y1.180 Melina's voice went to Tanith: 1000 is the graces' talk, not hers, and a talk's number was taken for a talk code

`2026-12-26` · FACT for the counts and the code, LIKELY for whose talk is whose until the owner's log shows it · `#devkit` `#talk` `#voice` · refs: K1065, K1068, QY230, 368528f0, `en-0116`, `en-0117`, y1.69, y1.129, y1.172; ER03 §1, ER04 §1; 0013 §21.7, §21.11

- **What the owner saw:** no recording for Melina in prealpha.14, though its reader reads the one file of talks that belongs to no map.
- **Why, LIKELY.** Her texts begin with 100, so her recordings stand under key 100. Her talk is 3000 and has no body. EldenNet tied a voice without a body by the talk's number divided by ten. That makes 300 of hers, and 300 is Tanith's code. So Tanith got her recordings beside her own, and nothing said so, for a speaker who has somebody isn't logged.
- **The mend is Engine's:** the speaker's key is the person's talk code. It needs no talk. The log now names each speaker whom nobody of ours has.
- **What was wrong here for a day:** "Melina's talk is 1000", in the jobs from `en-0110` on, in 0013 §21 and in y1.172. y1.129 and y1.69 had it right: 1000 is the graces' talk and hers is another of that block. So `en-0117` told 41 lines of the graces' talk, all under one key, and nobody has asked for Melina's.
- **For the next count:** a person without a body is asked for by the key, and a number that stands for somebody goes with the entry that shows it.
- **On the way:** 128 of the talk sheet's 6,924 voices with a recording have a number that no text has, and the reader missed them. It now follows the rows that the scripts name (0013 §21.11).

### y1.181 A list of signs learns the lines it is shown: three rounds of the asked deed on lines it had never seen

`2026-12-26` · FACT for the counts, METHOD for the reading · `#talk` `#tests` · refs: B148, B150, B152, c73b91a6, y1.179, `test/deed-signs` 82f59139

- **The counts, each on lines written before the list saw them.** B150: 1 of 45 ordinary lines wrongly taken, 6 of 22 askings known. B152: none of 60, and 5 of 15. With seven gaps of those 15 mended by cause (`test/deed-signs`): 3 of 24 wrongly taken, two of them by B152 already, and 2 of 12 known.
- **What it says.** Each round's lines are all found once they have been mended, and the next round's hardly better than before. The list is careful: what it takes for an asking nearly always is one. It knows about a third of what a new wording asks, or less, and more signs of our own making don't change that.
- **So:** its next signs should come from what players type, and a round of tests counts only on lines that nobody mended for. What a miss costs decides whether more is worth it: LIKELY little, for the person then answers as they would have without the list.
- **On the way:** beside the whole suites, one file and its test go through clang-cl, the linker and Wine in seconds, taken from the build's own commands. That is the quick check y1.179 asks for before a push.

### y1.182 Windows' decoder for XWM can be tried under Wine after all, but not with the ten bytes that a real XWM needs

`2026-12-26` · FACT for the trial, LIKELY for the ten bytes · `#devkit` `#voices` `#tests` · refs: O277, proposal 0022 §7, 0013 §24, K1076, K1078, `test/voice-files`

- **The trial.** Wine has the same class as Windows' `wmadmod.dll` and gives it GStreamer's decoder. With GStreamer's plugins unpacked beside it, not installed, the reader's way through `IMediaObject` runs from end to end: 44 packets of our own go in, and two seconds of a tone come out, as XWM and behind a FUZ's lips.
- **What it corrected at once:** Wine's decoder says "more input first" (0xC00D6D72, the newer interface's word) where the older one promises S_FALSE. The reader takes both.
- **What it can't show.** An XWM leaves out ten bytes of the encoder's options. Our own packets need theirs (1), Microsoft's LIKELY 0x1F, and a wrong value gives noise or nothing. No packer here makes a sound with 0x1F, so one real file on a PC decides.
- **A process of its own for the player's files** (K1081). In the one that reads the game's recordings a file would wait for up to two minutes behind "who is there", would find nobody where the game can't be opened, and would take the game's talk down with it if it brought the decoder down. So the messages have `no_game`, and `eldennet.dll` starts a second reader for these files alone.
- **A trap in our own code:** whoever empties `Recordings::take_heard()` for one answer throws away those that others wait for. `take_heard(ref)` takes one.
- **On the way:** the last frame of an MP3 with an old tag behind it was lost, for a frame counts only if another or the file's end follows. The tag is cut off first now. A file that begins with zeros and is no MP3 (M4A) was taken for one, until the kind asked for a frame's head at the very place where the zeros end.

### y1.183 A line's voice taken away: many rows name a voice that isn't there

`2026-12-26` · FACT for the counts, LIKELY for the rest · `#devkit` `#voices` `#talk` · refs: O267, proposal 0018 P2 and P3, Lodestar's round 57, `en-0110`, `en-0111`, `en-0116`, `en-0117`

- **The numbers alone say nothing:** of the talk sheet's 10,309 rows one has a text's number and no voice's, one the other way round. But some 1,250 different voice numbers lead to no recording (the expansion's left out), and some 1,200 texts with words have none under their number.
- **So there is a third way to silence a line** beside no number and a silent recording: a number that no sound has. Round 57 showed that a line whose number is none is skipped. What the game does when the number is there and the sound isn't, nobody has seen; the row's time-out, or the common one, may hold the line.
- **Whether a silent recording exists isn't known:** no count decoded one. And LIKELY it would have to lie in a bank that is loaded beside the speaker, so the way above comes first.
- **Both voices of a row have to be changed:** 10,301 rows have a second one, for the other voice of the player.
- **Whose rows:** the next passage up to the choice, which the reader tells already (0013 §20.8), is a handful of rows. No list by person is needed.

### y1.184 "Couldn't be read" was taken for "is gone", and the player's own file was deleted for it

`2026-12-26` · FACT for the cases, METHOD for the rest · `#voices` `#tests` · refs: O277, proposal 0022, 0013 §24.5, K1091, K1096, `test/own-voices-read` 52a554056 and 5e527e456

- **What was found by reading Engine's half, each shown by a small case first.** A file that gave no sound was put off the list, and everything that goes off the list was deleted. So a virus scanner with the file open for a second, or a sound that ended a few thousandths of a second before its stretch did, cost the player their file. And a list that was torn, held or of a later form was read as "no files": the next one that was added got number 1 again, over the one that lay there.
- **The rule that came of it:** "it isn't there" and "I can't tell" are two answers, and only the first may change what is kept. Nothing but the player's own doing deletes. The same holds wherever EldenNet keeps something of the player's; the settings do so already (`read_config`).
- **Two counts of one limit must be made the same way.** The minute was counted in whole milliseconds where it was written and in samples where it was read, so 1 to 23 samples too many passed the first and failed the second. 6,000 random sounds never met it: a limit's own edge has to be tried by hand.
- **A test without GraceUI.** The start, the list and the reading of the files in use need no page. A case of two starts in the stand-in game does it: a folder that stands at a file's name is, for Windows, a file that can't be opened, and lasts as long as the test wants.
- **Not seen:** real Windows, and what the page says of it.

### y1.185 The same fault looked for everywhere: four more places could write over what the player keeps

`2026-12-26` · FACT for the trial and the cases, by reading for the rest · `#shell` `#voices` `#launcher` · refs: y1.184, K1098, K1099, ESQ48, `test/kept-by-hand` 8584c73f, `test/put-in-read` fe7dcb83, `feat/support` 9a3ea5fe

- **Every reading whose file is written later was gone through.** Sound: settings, providers and keys (`read_config`, `held`), the config watch, the memory files (set aside whole), the save backups. Not sound:
- **A profile layer written by hand and longer than 8 KB** was lost at the first save on its page. `read_text` answers a file past its limit with NUL letters, for the parser to refuse by the size; the save wrote those as the `.bak` and then the new text over the file. Shown with the same lines under Wine: 8,192 letters are kept, 8,193 are not. So an answer that is meant to be refused must never reach a place that writes.
- **The list of voices chosen out of the game** (`chosen.json`), held or of a later form, counted as "nothing chosen", and the next list went over it. **`launcher.toml`** with one wrong letter was replaced by the defaults at the next Start (mended by Engine Support, with a copy beside it).
- **A folder that the player and EldenNet both write into** has no numbers that are ours alone. While one file is being turned into a voice nobody looks at the folder, so a `4.wav` that is copied in just then could get our next file put over it. The mend isn't a better look but a move that never replaces: what stands there gets a free name first.
- **`held` itself had a gap:** a file that another program is just deleting or replacing answers "access denied" even to the question whether it exists. Only "not found" says that it isn't there.
- **How it is held to:** the DLL's file functions stand by themselves (`win/files.cpp`) with tests of their own on both Windows toolchains. Before, they could only be tried inside the DLL.
- **Not seen:** real Windows, and the page's Save with GraceUI.

### y1.186 A power cut in the middle of a save: the content may come after the name

`2026-12-26` · LIKELY for the power cut, FACT for what our readers did with such a file · `#shell` `#launcher` `#tests` · refs: y1.185, K1117, ESQ49, `test/flushed` 932cdf47, `test/zeroed` dd27bb15, `test/launcher-old` ba72d915

- **What is known and what isn't.** EldenNet saves beside the file and renames over it. Microsoft's page on file caching says that written data is held back for a while and is lost if the power goes before it is flushed. It does not say whether the rename can reach the disk earlier than the content, so that half is LIKELY, and no emulator shows it. What would be left is a file of the right name that is empty, or of the right length with nothing but zeros.
- **The mend before the fact:** the new file is flushed before the rename, in the one place both writers use (`win/files.cpp`), and in the launcher by Engine Support. The answer of the flush isn't looked at: a disk that can't do it still has to save.
- **The mend after it:** `read_config` answers a file of zeros alone as an empty one. Before, settings, providers and keys were refused, and since a refused file is never written over, their pages stayed shut until the player mended it by hand; `files.json` and `chosen.json` went over the list that was set aside last. One letter of any other kind, and the file is the player's.
- **A trap on the way:** `read_text` answers a file that is too long with zeros as well, for the parser to refuse by the size. Taken for an empty one it would have been written over, so the length is asked first.
- **An empty file wasn't harmless everywhere either.** `settings.toml` and `secrets.toml` take one, `providers.toml` was refused for its missing schema. It counts as none now, at the start and when it is read again.
- **Shown by** a start of the launcher on five such files: before, settings and providers were refused and both lists set aside; now none is. That the keys were refused too is by reading: with no provider nobody asks for them in that start.
- **From the round on fe7dcb83:** MinGW's library copies a file over no other, even when told to (`copy_file` with `overwrite_existing` answers "File exists"), so the launcher's second `launcher.old.toml` failed in that build alone. Copied beside it and renamed, it works in both, and a copy that stops half way no longer costs the one before.

### y1.187 OGG files, the first real XWM, and the count of voices that comes out

`2026-12-26` · FACT for the reading, the cases and the owner's log, LIKELY for why the counts fit · `#voices` `#devkit` `#tests` · refs: O277, K1123, K1131, y1.173, y1.180, 0013 §24.1, §24.4, `test/voice-ogg` d373568c8 and 32a5bed1a

- **A real XWM of the owner's was read** by Windows' own decoder with `prealpha.16`: 212.7 s of sound in 0.8 s, and it sounded as it should. So the ten bytes that an XWM leaves out, and that we could only suppose (0013 §24.4), are the right ones for at least one real encoder. Three WAV files took 0.1 to 0.3 s. No FUZ yet.
- **OGG cost one more source file of a library that is there already:** libogg's reader of pages. Files by a common encoder (`oggenc`), at six settings and rates, are read; Opus and FLAC in the same pages are told apart by the first packet and refused.
- **libvorbis trusts a file's code books too far for a stranger's file.** A head of some bytes may announce 8 million entries, and two lists of that length are laid on the stack. So the books are read and counted once, by libvorbis's own reader of them, before the decoder is made.
- **A fuzz target behind a checksum tests nothing but the checksum.** An Ogg's page with one changed bit is thrown away, so the target gives each page the sum it should have first. 220,000 runs with the sanitizers then found nothing, but for one harmless line in libogg at an empty buffer, which is no longer reached.
- **The neighbour's target found what mine didn't.** Run again after the decoder had moved, the one over the game's own recordings met a head with 33 million samples a second: the limit of 60 s was counted at that rate, and room for 2.7 GB was asked for before the first packet. The program's memory limit made a fault of it, so nothing else came of it. A limit that is counted in a number out of the file needs a limit on that number first.
- **The voices' count:** the owner's log has 97 people with 8,867 recordings, each counted once now. y1.173 had reckoned some 8,770 different ones, before the reader followed the rows that scripts name (up to 128 more, y1.180). The two meet. Melina has her own voice, heard by the owner.

### y1.188 A line lives as long as its sound, and the voices' banks hold sounds that are no recording

`2026-12-26` · FACT for the counts and for Lodestar's round, LIKELY for the silence · `#devkit` `#voices` `#talk` · refs: O267, proposal 0018, y1.183, Lodestar's package 67 (54), `en-0111`

- **The third way of y1.183 is answered, by Lodestar in the game:** a voice's number that no sound has doesn't hold the line. The game goes on at once, as with no number. And a number that looks free needn't be: one of nine nines played an effect of 7.8 s, and the line stood as long. I had called it LIKELY free.
- **So a line lasts exactly as long as the sound its number leads to.** What could silence it and hold it is a sound that is there, is silent and is long enough.
- **Such sounds LIKELY are there.** Of the 11,577 sounds in the voices' banks 72 are no recording: they are made as they play. A maker of silence is one such kind, a maker of tones another; which these are wasn't counted. And 27 rows of the talk sheet lead to a sound's entry with no recording behind it, by the ordinary rule for a voice's name.
- **What isn't known:** the kind, the lengths, and in how many banks they lie. LIKELY each lies in its own map's bank, and is of use beside that speaker alone. A count of these would be a new question to the owner. It waits: the voices' loudness, which Lodestar has found as one number, comes first.
- *Later, 2026-12-27:* counted: all 72 are LIKELY silence, and one of 5 to 15 s lies in the bank that LIKELY is always loaded: y1.193.

### y1.189 A silent recording is told by its head, and what a hostile script could cost

`2026-12-26` · FACT for the trials with libvorbis and for the times, LIKELY for the game's own files · `#devkit` `#voices` `#tests` · refs: y1.187, y1.188, 0013 §21.12, DataPiler DP65, `test/silent-count` 854e66df5, 8fbfb7a1c and 0491d8e2f, K1143, K1147

- **Whether a recording is silent stands in its head,** so counting them needs no decoder. libvorbis's encoder packs a stretch without any sound in packets of one byte: 141 bytes a second at 48 kHz. A faint noise already gives 4,500 to 10,000 bytes a second, and one click in silence a largest packet of 33 to 50 bytes. So the largest packet is the better sign of the two: it tells a silent recording from one that is silent but for a moment.
- **The count is built and is asked of the owner with the next run they make anyway** (DP65). The maker of silence is known as number 101 from other people's notes alone, so the count gives every maker's number and what lengths come out under that reading.
- **The way back from a sound to a number:** a bank holds the sum of a sound's name, not the name. So a silent sound is of use only if some row's number leads to it. That is why the count asks for the rows, not only for the sounds.
- **A limit that was right for one caller was too wide for another.** Listing the flags a talk script asks may take 100 million steps, "a few seconds", which is fine for a job on the PC. The question for the game's next lines used the same limit, while somebody waits at the talk. A fuzz round found a script of 1,140 bytes that used it up: 1.2 s. With a tenth of it that is 0.13 s, and the answer says that something was left out. Of ten scripts of the game's together 4,223 states were counted, so LIKELY none comes near the limit.
- **Every place in the reader that makes room by a number was gone through** after the find of y1.187. Each is held against a fixed limit or against the bytes that are there. The one of y1.187 was the only one whose limit was itself counted by a number out of the file.
- **Two finds in Engine's shared collection of voice files, by reading (mended by Engine, K1147):** a folder used by an older and a newer EldenNet in turn lost its list, since the older one sets the newer one's list aside; and one file with the highest number in its name used up all numbers that follow.

  *Later (2026-12-26):* the fuzz round is through: all 22 of the reader's targets, five minutes each, with the sanitizers. The slow script was its one find; mended, that target ran clean again.

### y1.190 Somebody at hand could be gone for one reading, and nothing counted it

`2026-12-26` · FACT for the code and the cases, LIKELY for what happened in the owner's session · `#reader` `#floating` `#tests` · refs: K1150, WHY§569, WHY§572, y1.124, `docs/ops/probes/2026-11-22-l5.md`, `test/near-list`

- **What was seen:** in the owner's session with `prealpha.16` two pictures, two seconds apart, have the war counselor's answer once over his back and once at a man's height, in his lap. The log has him in each of its looks, with `soft_world=0`.
- **His height can't get lost.** A body's object is copied whole, so its row, its model and its handle come together or not at all; a row that has answered is never forgotten; the tables and their proof are given once. So by reading alone there is no way for him to be in a snapshot without his height, once it was read.
- **So he himself was missing, LIKELY from one reading or two.** The words then hang for a moment at an ordinary height over his last known place. Missing for longer than 150 ms he would have sent them to the foot of the screen.
- **The likeliest way:** EldenNet's thread reads beside the game, which LIKELY fills its list of who is near anew and then sorts it. The walk stopped at the first element beyond 40 m, "the rest are farther", so with one far body at the front everybody was gone, and nothing was counted. Whether the list is still the same was judged by its two ends alone. Lodestar's fifth round had seen it out of order once.
- **Two more silent ways:** a list caught half filled, and a body that the game has let go of while its list still names it: the walk stops there, and those behind it are missing.
- **The mend (a trial, offered):** the whole copied list is looked at, up to 128 elements, and sorted by us; and whoever was on it up to 300 ms ago and isn't now is looked at once more, at the same address and by the same handle. They are told as before, unless they are switched off or out of reach. Four checks fail without it and pass with it. A body that has left for good is told for at most 300 ms longer, and only while its object still stands.
- **The next log will tell:** the line `reads` has `kept_world`, how often somebody was told although the list had left them out, and a list out of order now counts in `soft_world`. Both at nothing through a long session would speak against this reading.
- **What else went by one missed reading:** the time since somebody came within reach began anew. The hint, the voices and the called have a hold of their own.
- *Later, 2026-12-26:* counted on the game's own tapes and tried with the talk key: y1.191.

### y1.191 The list of who is near, caught wrong: counted, and what it does to the talk key

`2026-12-26` · FACT for the counts and the cases, LIKELY for the owner's giant · `#reader` `#talk` `#tests` · refs: y1.190, K1155, Lodestar 55, `docs/ops/probes/2026-11-22-l5.md` ("The near list beside the game"), O255, `test/near-list`

- **Lodestar counted it on ten tapes** (6,838 lists in 50,461 looks, one about every 200 ms, in the game's own order and with no end at 40 m). In 100 of the 6,707 lists with a neighbour on both sides somebody was missing who stands in both neighbours: 68 lists were empty, 10 held less than half, 22 missed somebody else. In 31 of the 6,838 somebody beyond 40 m stood before one within; a walk that ends there would have lost 147 bodies in them. Practically nobody was missing twice in a row, so 300 ms cover it.
- **It takes a crowd:** each of the seven tapes with some 30 to 110 on the list shows it, none of the three with about ten.
- **An empty list** is LIKELY the same thing, caught just after it was emptied; a tape doesn't tell it from a copy that failed.
- **A slow reader is out:** in all 204 `reads` lines of `prealpha.16`'s log `throttled` and `soft_world` stand at nothing (K1155), and that version counted no list out of order beyond 40 m.
- **What a player had of it:** the talk key pressed in such a look opened the chat box with nobody in it, and the line typed went to whoever a decision picked. Three ways tried with the reader and the core together: a far one first, the person not on the list yet, the list empty. With the mend the box opens on the person in all three; whoever has truly gone for a second is not kept.
- **Tried in the stand-in game too** (`--near-list` of `fakegame`, `launcher-eldennet-near-list`): the list wrong six times in some 30 s. Without the mend a recording has nobody at hand in 17 of 243 looks; with it everybody is there in all 293.
- **The log's own word was wrong for the commonest case:** the line `floating` has `seen`, whether the newest look had the speaker, and a look with nobody at all in it wasn't counted as the newest. Mended with a case; in `prealpha.17`'s logs `seen=0` can be relied on and `seen=1` can't.
- **A fourth way, found by Engine Support's reading (ESQ51):** the game sorts the list in place, and copies an element to its new place before the one it stood in for is put down again. Caught between the two, the list names one body twice and another not at all. The missing one was brought back already; the double was told a second time, two of one handle. It is dropped now, and counted in `soft_world`. Two of our own cases had made a crowd of the same few bodies repeated, and hid that: they have a real one.
- **And a fifth, by chance's own hand:** a case that damages the list at random (1,500 looks at 12 people and at 48) found that the mend stopped short in a crowd. A reading tells the nearest 32 within 40 m. With more there, a damaged list still filled the reading with people farther off, so whoever was missing stayed so, even at arm's length: more than half of the damaged looks at 48 people were wrong. One who was missed now takes the farthest one's place. The case stays, for whatever is changed here next.

### y1.192 A soldier who hasn't noticed anybody may have no side, and that is no peace

`2026-12-27` · FACT for the code and the case, LIKELY for the game · `#combat` `#tests` · refs: WHY§1771, WHY§2047, `docs/ops/probes/2026-11-22-l5.md` ("Soldiers stand on team 48, and they attack")

- **What was read:** since d44a5c784 a fighter's call is told that the Tarnished struck first, where somebody stood without enmity, lost health and is a foe from then on. "Without enmity" was every look whose live team is in no hostile set, and so also team 0, which names no side.
- **But some soldiers stand on 0 until they notice somebody.** Lodestar's tapes have one of them on 0 for 215 s at the camp, all of it unnoticing, and every soldier who had noticed on 48 (673 s summed over the bodies). Others stood on 48 without having noticed anybody (317 s). So whoever crept up on a soldier would LIKELY have been told as one who struck a man with no quarrel. No word of a prompt uses it yet, so no player has met it.
- **Tried through the whole core** (a soldier on 0 for two seconds, struck, on 48 in the same look): his call was told "now". One on 26 before the blow is told "now" too, as meant, and one on 48 throughout nothing.
- **It isn't so for people we know:** Tragoth, Okina and Jerren stood in peace on 0 in the festival's fight, before anybody called them and after the general's fall. With a persona 0 still counts as peace.
- **The mend (a trial, offered on `test/struck-first`):** a look at a card on a team that names no side is neither peace nor enmity, and what was seen before it holds. So a soldier struck in peace stays so when his side is gone for a while in between.
- **Not covered:** a kind of foe on a team that is in no hostile set still counts as at peace until it strikes. The set isn't known to be whole (WHY§1771).

### y1.193 The game has silent sounds for its voices: three that rows lead to, two of them 5 to 15 s long

`2026-12-27` · FACT for the counts, LIKELY that they are silence and that the one bank is always loaded · `#devkit` `#datapiler` `#voices` `#talk` · refs: O267, proposal 0018, WHY§2053, y1.188, y1.189, 0013 §21.12, DataPiler DP65, `en-0120`

- **72 of the voices' 11,577 sounds have no recording, and all are of one maker,** the one taken for silence. 69 of them last under 3 s, lie in one bank, and no row of the talk sheet leads there. One lasts 3 to 5 s (19 rows) and two 5 to 15 s (9 rows), none longer.
- **The two long ones lie in two banks,** and one of these is the bank that goes by no number, LIKELY loaded everywhere. Five of the 52 people asked about have a voice in one of the two.
- **No recording is silent or nearly so:** each of the 9,825 with a head holds more than 4,000 bytes a second. y1.188 thought of a second maker, of tones; there is none.
- **What it means for the takeover:** a line made to lead to the long one of the common bank would LIKELY stand unheard for 5 to 15 s, whoever speaks. 74% of the recordings last under 5 s, so for the time of most lines that is enough. The voices' loudness can stay alone.
- **A sign that a sound outside the speaker's own bank plays:** in Lodestar's round a number that looked free played an effect of 7.8 s (y1.188).
- **Not known:** the exact lengths (on the PC the reader sees them), whether a row leads to that very one, and whether the bank is there in play. A trial in the game settles the last.

### y1.194 The number of a silent sound can be had from its bank alone, without a row

`2026-12-27` · FACT for the method and the tests, LIKELY for the game · `#devkit` `#voices` `#talk` · refs: O267, proposal 0018, y1.193, 0013 §21.13

- **What was missing:** to have a line stand unheard, a row needs the number of a silent voice, and a bank holds only the sum of its name. y1.193 left open whether one of the 9 rows leads to the long one of the common bank.
- **The sum can be undone:** it is a multiplication and an exclusive or for each letter, and both go backwards. Half of the nine digits forwards from the beginning, the other half backwards from the end, and where the two meet is the number: 200,000 steps instead of a thousand million, some ms.
- **Any number with the sum does,** as the game looks an event up by the sum alone. By chance about every fourth sum has a second number of nine digits. The one that a text of the talks has is taken, else the lowest.
- **Built as one more question of the reader's process** (version 13), asked with one voice of the person and answered with up to eight numbers, their lengths, and whether they lie in that person's bank or in the common one. The numbers stay in memory.

### y1.195 An event with an entry that couldn't be read isn't called silent

`2026-12-27` · FACT · `#devkit` `#voices` · refs: y1.194, en-0111, en-0120, 0013 §21.13

- **The gap** (Engine Support's, from reading the change): the bank's reader passes over an entry that is shorter than it says, and counts it. When that was what an event does, or a sound in the group that it plays, the rest of the event could look like silence alone, though something in it wasn't known.
- **Not so in the game's files:** on the owner's PC (2.7.2.0) every one of the 50,552 entries in the 74 banks was read, and no event plays anything outside its bank. So nothing told so far changes. After a game update it may.
- **Mended:** such an event is told to play more than was read, and is no silent one. A sound under more groups than are followed (32) counts in the same way. The tests fail on the reader as it was.

### y1.196 A sentence asked for again holds up the ones after it, so it goes first

`2026-12-27` · FACT · `#voices` `#pacing` · refs: WHY§2062, O260, test/second-try

- **From reading the voices' second try** (397cc0074, 262fbd24d on wip/b33). The speech server is asked for one sentence at a time, and a second try was put behind all that waited. A page says its sentences in order. So after a first sentence that ran on, the ones behind it were made and held back for it, and a page whose reading time ended before the second try came gave up all of them. Tried on a page of three sentences with 4 s to read: back after 3 s, all three are said; back after 6 s, none. Before there was a second try, the two good ones would have been heard.
- **Mended by the order:** the second try goes before all that waits. It costs the page one sentence's time and no longer that of the whole reply.
- **A line's two limits must know each other.** A line of their own waits for its voice up to 20 s, and is good for 30 s after it was written. One that first waits 10 s or more for something else, such as the game's own text on the screen, came to its end while it still waited for a voice that never came, and wasn't shown at all. The wait ends half a second before the line does now, as it did already for lines with a time to be said by.
- (METHOD) A new wait is held against every other limit that runs at the same time, with a test each.

### y1.197 The ten gaols end their fights by one shared event, so two more falls are known

`2026-12-27` · FACT for the numbers and for the name on Stormhill's bar, LIKELY for the peninsula's prisoner · `#devkit` `#flags` `#lore` · refs: en-0067, en-0065, y1.114, y1.127; asked by Lore (68)

- **Two falls for the catalogue, both from en-0067:** the prisoner of the Stormhill Evergaol is body 1042370800 on `m60_42_37`, and 1042370800 is set when that prisoner falls. The one of the Weeping Evergaol is body 1042330800 on `m60_42_33`, and 1042330800 is set in the same way.
- **Why these are the gaols:** the fights in the gaols share events of their own (90005880 for the fall, 90005882 for the bar; the plateau's has its own in place of the first). Ten fights in the whole game use them, as many as there are Evergaols, one on each map. On the peninsula's maps and on Stormhill's there is one each.
- **Who they are:** the name on Stormhill's bar holds "crucible knight" (en-0065). The name on the peninsula's was never asked. The body's model is 7100, and that this is a warrior of Zamor is a lead from outside.
- **`boss.gaol_prisoner` is Darriwil, in the Forlorn Hound Evergaol:** the name on the bar of 1044350800 holds his (`leads/bar-names.json`), and the map is `m60_44_35`, in the south of Limgrave. "By the lake" in the catalogue's note misleads.
- **Taken back?** Seven of the ten were asked about in en-0104 and never are. These two were not asked. The event is the same, so LIKELY neither are they.

### y1.198 The Royal Grave Evergaol's fall is known, and who is held there isn't yet

`2026-12-27` · FACT for the numbers, LIKELY for which gaol it is · `#devkit` `#flags` `#lore` · refs: y1.197, en-0067, en-0121; asked by Lore (69)

- **The fall:** body 1036500800 on `m60_36_50`, the map next to Caria Manor's on the east. 1036500800 is set as that prisoner falls, by the event that the gaols share.
- **Who it is:** the name on the bar was never asked. The body's model is 3600, and one other fight of our leads has it, in a tunnel (`m34_12`).
- **en-0121 asks for it** with two pairs of words, and for the peninsula's prisoner too (DP38). It is tried on the invented game and waits for a run that is needed anyway.

### y1.199 A sample is judged by its own sentences alone

`2026-12-27` · FACT (read in the code, each shown by a test) · `#devkit` `#voice` · refs: WHY 2075, WHY 2062; asked by Engine (K1219); branch test/samples-pace

- **The way from an old `chosen.json` to a new one holds:** the player's choices stay, EldenNet's own are made anew, the old file speaks until the new sound is there, and a list written halfway is carried on with at the next start.
- **One run-on counted for several:** sentences ask for their voice together, and the server has one at a time. When the first was let go, the clock of the next still ran from its asking, so it was judged late for the first one's time. Two late ones in five give a sample up, so one incident could be enough. Mended: the clock starts again when one is let go.
- **Behind one that was let go, late tells nothing:** a server that doesn't notice the hang-up makes that sentence to its end first. The second try of a sentence isn't counted either, as `judge` has it already.
- **Asked for ever:** somebody with a file but no choice, whose lines can't be read, was asked for again as soon as four others had pushed them out of what is held. With eight such people a test counted 500 questions and no end.
- **On the page** nobody counted as having a voice until their new choice had come, so none could be given to somebody else. With the voices off it would have stayed so.

### y1.200 A package is built with the probe option on, so a fault of the plain launcher shows in no package

`2026-12-27` · FACT · `#devkit` `#launcher` `#build` · refs: WHY 2076; branch test/plain-launcher

- **What happened:** the tester's note (19dcbfa61) left three names in the launcher that only the part with pictures uses. With `EN_PROBE` off that part isn't compiled, and clang-cl refuses an unused name, so the launcher that a release needs didn't build. The packages for tests are built with the option on and were in order.
- **How it was found:** by the whole build in a tree of mine with the option off. The voice tests and the DLL alone would not have shown it.
- **A build that stops leaves older files behind.** The three sound cases passed after it, with the launcher of an earlier build. A case counts only when what it starts was linked after the last change.
- (METHOD) A change to the launcher is built with the option on and off before it is merged.

### y1.201 A name that nobody knows: what the detector takes for one, asked with 20,000 words

`2026-12-27` · FACT (counted with the shipped content of feat/lore 5fabbdce8) · METHOD · `#devkit` `#lore` `#knowledge` · refs: B182, V94, V95; branch test/name-asked

- **What it is:** a question that names somebody whom no text of the content holds gets one line in the prompt, that the speaker knows nothing of them. It has to be sparing: a line about an everyday word would make a character deny a thing that everybody knows.
- **Counted:** of 197 questions on the game's own names, the people and places of the base game are all known; unknown are the expansion's people, some items, and Serosh, Leonard and Polyanna. Of 380 questions as a player would type them, 24 named something, about a third of them rightly. Of the 3,000 most used English words about 290 pass for a name in small letters, nearly all of them words that nobody would ask a character about.
- **What it costs:** 0.06 to 0.2 ms a question, 3 ms at the most.
- **Two texts were missing** from what counts as told before: what somebody near has just said, and the game's own next line that a reply is to tell. The prompt could deny a name that stood in it. Mended, with a case.
- (METHOD) A rule that looks at words is tried on a whole list of common words, and on questions as people type them. The list shows how large the gap is, the questions show whether it matters. The list itself (its data is under a share-alike licence) stays out of the repository.
- **Later (2026-12-27, on feat/lore 561e30142, B183):** 12 of the 380 questions are left, about half of them rightly named, and 277 of the 3,000 words. Of our own 128 characters three are told as unknown by name, Polyanna, Maureen and Ravenmount: their files give a description in place of a name, and the name is the game's alone.
- **Later (2026-12-27, on feat/lore 486de25d0, B184):** six of the 380 questions are left, all rightly named (football, karate and the like). Of the game's own names only the expansion's are left, and made-up ones are still told as unknown. A question costs what it did.

### y1.202 Voices by name, one sentence a request: tried with 200,000 replies, and what a second recording under one name may do

`2026-12-27` · FACT (tried with a program over the shipped code), LIKELY for the servers · `#devkit` `#voice` `#privacy` · refs: WHY 2082, WHY 2083; asked by Engine (K1247); branch test/said-apart

- **The order holds:** 200,000 random replies of up to six sentences, handed over in random pieces and on random pages, with a voice that is slow or fails, made 644,698 orders. No word was lost or said twice, none came out of its order, and no order held two sentences.
- **The names hold:** of our 128 characters no two get the same file name, and none becomes a number.
- **A second recording under one name:** some servers go on using the copy that they were given first. There a sample that EldenNet replaced by itself would have changed nothing that is heard, while the log told of a change. LIKELY, from the code and our own guide. Engine has taken that exchange out since (WHY 2082, 2083).
- **A test that looks at one request must look at all of one line's:** since each sentence is asked for by itself, a line is several requests. One case still compared the first alone and failed. It puts them together again now.

### y1.203 Deleted from the page, still in the file: what one memory's delete has to take with it

`2026-12-27` · FACT (each find shown by a test that failed first), LIKELY where it says so · `#devkit` `#memory` `#privacy` `#store` · refs: O282, WHY 2085, MEM §9.5; asked by Engine (K1252); branch test/one-memory

- **The words stayed in the save's file.** In the write-ahead log, which a Forget empties and the new change didn't. And in freed pages: `secure_delete = FAST` clears what it writes anyway and leaves a freed page as it was. A character's journal over about 1 KB lies partly in such pages. The second held for a full Forget as well, in every package so far. Mended with `secure_delete = ON` and an emptied log.
- **What was freed before that** stays until its page is used again. Only a `VACUUM` would clear it. The copies in backups keep the words by design: they are the undo.
- **A line asked for with the old memory** was still said after the delete. **A talk begun before the store had answered** was told the deleted talk from the session's own copy. Both go with the change now, as with a Forget.
- **In order as it was:** a rollback brings nothing back, a memory job under way is asked again from the changed journal, an open page says "Gone" by itself, and no log holds the words.
- **What may come back, LIKELY:** an entry that is made from other memories, such as how somebody sees the player. It is written anew from them at the next update.
- (METHOD) Whether something is deleted is asked of the bytes of the file, not of a query. And doctest ran a test with two groups of three SUBCASEs three times too often, with none of the second group chosen, so nothing had been deleted there: loops are safer.

### y1.204 Proposal 0023 read before it is built: numbers given twice, an index that keeps words, and what an old version doesn't tell

`2026-12-27` · FACT for the first two (a test each), LIKELY for the others (read, not tried) · `#devkit` `#memory` `#privacy` `#store` · refs: O282, O283, proposal 0023, MEM §2.3; branch test/memory-numbers

- **A memory's number was given again.** The design says never. The store keeps `next_keepsake` in every version, and nothing read it back: the next number was reckoned from the memories still on the list. When the newest had left, by the player's delete or as the lightest, the next new one got its number. Since O282 an edit goes by the number through every version kept, so it could reword another memory, seen after an older save is loaded. Mended: the journal reads its next number back. Playthroughs from before may hold one number for two memories; `since_pt` tells them apart.
- **FTS5 keeps what was deleted.** The word index made ready in the first migration (`memories_fts`) only marks a deleted entry, and the word stays in the file, whatever `secure_delete` says: twice in our trial with SQLite 3.54.1 and 200 rows, after an emptied log and closing. With FTS5's own option `secure-delete` it is gone.
- **An old version doesn't say why a memory left it:** as the lightest, or let go by the model because it no longer matters. The second kind, such as a paid debt, would come back as if it still held, if all are taken in. One that left while its group had room was not put out for its weight.
- **A row has one wording, a journal has versions.** A row made before the cut of a rollback and changed after it would keep the later words.
- (METHOD) I had told Engine that a number is never given again, from the design's sentence and the stored field, without looking for the place that reads the field. A field that is written and never read is worth a search of its own.
- *Later (2026-12-27):* the mend trusts the number stored, and the old code had stored it too low once the newest memory had left. So a playthrough begun before it can still give a number that an older version holds. The migration of proposal 0023 has to set the next number past the highest in any version, and an edit has to find its memory by number and `since_pt` together (QY280; by reading, not tried).

### y1.205 The first offers of the guide and of the witch: what a no leaves open, by the flags alone

`2026-12-27` · FACT for what the scripts ask and set (en-0092, en-0096, en-0109; game 2.7.2.0); LIKELY for what it means · `#devkit` `#datapiler` `#talk` `#quests` · refs: y1.72, y1.78, y1.80; DP52 to DP54; Lodestar 62

- **The guide:** the road where she comes by herself needs 4681 clear, and no script that was read clears 4681 again. So her first offer LIKELY comes once. 4680, her accord, has a second road, with 4655 and 1042379200 set and 4653 and 4654 clear: LIKELY the entry for her in a grace's list, where the offer stands until it is taken.
- **The witch at the church:** her talk sets 1042369408 while 1042369407 is clear, LIKELY by a no, and 1042369407 can still come after it. So she LIKELY asks twice. 1042369410 ends it, and what a second no does isn't known.
- **Leaving with the question up,** if the game has saved: the guide's first offer LIKELY doesn't come again, the witch's talk LIKELY does, without her call (it asks for 1042369412 clear).
- **Not answered by any run:** how many lines stand before a question, whether chance picks among them, and the same for Kale, Fia and Sellen. The reader's `lines` could tell in play (0013 §20.11), or a count that the owner allows.
- **Silent sounds in play (Lodestar 62, its package 69):** for one person and three lines, a line whose voice leads to one of them isn't heard, nothing else sounds, none is skipped, and it stands as long as the sound lasts, within 0.07 s. Both lay in the common bank, so LIKELY they do for everybody (y1.193).
- **Later (2026-12-27, Lodestar 70, its round 64; FACT for one play):** the witch says seven lines before her question, and the first six were the same in the same order when she began anew. The number in the menus' memory that tells which entry of a list was chosen held nothing at her question, before or after the answer. So it can be held against the numbers on offer for a list alone, never for a box with a question.

### y1.206 The search model's fast way added a wide row up in 32 bits, which need not hold it

`2026-12-27` · FACT · `#recall` `#method` · refs: 0023 §5.3; O283, O284; test/recall-wide 3fe8d4b56; QY282

- **What was wrong:** `multiply_fast` takes a row of numbers as whole ones up to 32,000, times one byte. The note at it reckoned one of the eight sums, which holds 4,096 numbers. The eight are then added up, in 32 bits as well, and from 529 numbers on that need not fit. With every number at its largest a row of 544 gave -65,130 for 69,088.
- **What came of it: nothing yet.** The shipped model's widest row is 1,536. In 140 texts its largest sum was 14.2 % of what 32 bits hold. Another net could give a wrong number without a word, and the search would only seem a little worse. Now the eight are added up in 64 bits.
- **The lesson:** a bound that a note proves for one step says nothing of the step after it. The test for it is the largest input at each width, held against the plain way; the comparison with the published numbers could not have shown it.
- **Beside it:** room was made for what a file's head says before the file was asked whether it holds it. A head of 200 bytes could ask for terabytes and end in an exception instead of a refusal.

### y1.207 A list of memories that the file refused whole, and three lesser faults in what is remembered

`2026-12-27` · FACT · `#memory` `#store` `#method` · refs: MEM §2.3; 0023 §5.1; O283; test/journal-eight 6059aba02, test/journal-wide 9f8d0475d; QY284 to QY286, K1292

- **The fault:** since e0b1a41f8 (2026-12-22) the memory job could hand over eight memories and up to six of others beside them, while the file's own check on `npc_journal` takes eight in all. A list of nine was refused as a whole version, so the character kept nothing of that talk. `StorePath::commit_journal` doesn't look at the answer, so nobody was told. In the owner's logs of five sessions it never came up (K1292).
- **The mend in two steps:** prealpha.20 drops the least of all beyond eight. With the memories as rows of their own, migration 0006 makes the table anew and takes fourteen.
- **Why no test saw it:** the cases of the job end at its answer, and the store's cases began with lists of their own. Neither gave the job's largest answer to a real store. The new case does.
- **New memories had no numbers in the next talk:** the core reads a character's memories right after they are kept, and the store numbers them for the search later, in idle time, without telling anybody. The core now asks again after a second, then after twice as long each time, eight times at most. Asking at the next talk's start would be too late for that talk's first line.
- **What is never forgotten could be named over:** the memory model may say that a memory no longer holds, and only one of the Tarnished was spared. Now every memory of a weight of 0.7 or more is. And one that is over leaves a full room first, whatever it weighed.

### y1.208 The witch's first talk at the church: which of its flags brings the same lines back

`2026-12-27` · FACT for what the scripts ask and set (en-0082, en-0092, en-0095, en-0109; game 2.7.2.0); LIKELY for what it means · `#devkit` `#talk` `#quests` · refs: y1.72, y1.80, y1.205; Lodestar 64, 65

- **Three roads, chosen by 1042369407 and 1042369408:** both clear, the first talk, which sets 408, 407, 405 and 406; 408 alone, a road of its own, which sets 407, 410 and 1042362732; 407 set, which sets 409, 410 and 1042362732. So the second question isn't a part of the first talk, and only after the second or third road she goes.
- **Nothing asked tells that the first lines were heard:** 406, set by the time the question is up, is asked nowhere in this talk, and 412 only for her call. So quitting to the title with the question up LIKELY brings the first talk again from its beginning, as long as 407 and 408 are clear. After a no it doesn't come again.
- **408 isn't a part of a yes:** in play, over the talk that gave the bell, 407 was set and 408 never was (FACT for one talk, Lodestar 65, its round 45). So it stands for the no, or for leaving her.
- **Not known:** whether walking away ends the talk, and whether that sets 408. How far off the player is is no flag, and the runs leave it out.
- **Later (2026-12-27, Lodestar 70, its round 64; FACT for one play):** running off while she speaks ends the talk and does not set 408. After the title and a loading she began anew, with the same six lines in the same order. So 408 is LIKELY for the no alone. With a yes the flags came in this order: 415 as the player drew near, 406 and 412 as the talk began, then after the answer 407 with 60110, 405, then 409 and 410 while 415 was cleared, and last 413. That fits the roads above: 407 first, and 409 and 410 by the road that asks for it.

### y1.209 What a character with many memories costs: reading them on the core's thread is the largest part

`2026-12-27` · FACT for the build and PC here (GCC, one thread, the least of three or four goes); LIKELY for a player's PC · `#memory` `#recall` `#performance` · refs: 0023 §5; test/recall-numbers f3007dc35; y1.207

| Memories | The store keeps the first list | The store reads all | The core takes them in | Choosing eight for a line | A new journal version |
|---|---|---|---|---|---|
| 100 | 1.1 ms | 0.2 ms | 1.9 ms | 0.3 ms | 0.4 ms |
| 1,000 | 5.2 ms | 1.1 ms | 19 ms | 3 ms | 0.5 ms |
| 5,000 | 25 ms | 5.6 ms | 100 ms | 18 ms | 8.4 ms |

- Invented memories of 18 words and three subjects, numbers of 384 each. The time the model takes for the line itself isn't in it.
- **Taking them in** is reading each one's JSON and cutting its words to their stems, 20 µs a memory. It comes with every read: an approach, a talk, a kept journal, and now up to eight goes more until the numbers are there. All of it is on a thread of EldenNet's own, so no frame waits for it.
- **Memories that say nearly the same** double the choice at 5,000 (36 ms), since each is held against those already told.
- **What it means:** a talk writes five new ones at most, so 1,000 are 200 talks with one person. No change is needed. Should it ever be, what was taken in once could stay as long as the row's text is the same. The row's number alone doesn't tell that: a change by hand puts other words into the same row.

### y1.210 Four faults between the memory model's answer and what is kept, and how long that answer is

`2026-12-27` · FACT for the code at 27a55b773 (read, and each shown by a case); LIKELY for what a model writes · `#memory` `#recall` `#llm` · refs: 0023 §5; MEM §2.3, §3.5, §3.7; O283; test/recall-second; K1304, QY289

- **Two memories of one line: the second went.** A new memory that cites the same events as another new one counts as the same moment and is dropped. That is right for what was seen to happen. But players tell two things in one line, a horse's name and a sword's, and the job is now asked for one thing each. Now, where nothing but lines of the talk is cited, only a memory that says the same goes: more than half of the shorter one's words are the other's too.
- **An answer cut short was asked for again in the same words.** The client ends it as an error, and the core made "the provider's fault" of every error. So "Answer shorter" never reached the model, and one talk could cost nine calls that all end alike: three of the client's in each of three goes. The core now keeps the client's word for cut short and for empty, and the client no longer repeats a cut one: three calls at most.
- **Another search model, chosen while the game runs:** whoever's memories were held already kept the old model's numbers, which count for nothing under the new one, until their next talk ended. Now they are asked for anew as soon as the model changes.
- **An answer of the store's from before a write stood in for the one after it.** While a character's memories were on their way, no second reading was asked for, not even after a new memory was written. The one on its way is now let go. The repeated asking of y1.207 had made this likelier.
- **How long an answer is,** counted with two public models' word lists (Qwen 2.5 and Mistral Nemo) on invented memories of 14 to 23 words:

| New memories | On one line | Indented |
|---|---|---|
| 3 | 475 to 490 tokens | 572 to 585 |
| 5 | 696 to 718 | 853 to 873 |
| 5, and two changed | 961 to 989 | 1,178 to 1,204 |

  The slot's 500 tokens dated from three memories without subjects; Engine has raised it to 1,200.
- **Forget and delete while numbers are made:** nothing found. The store does it all on one thread, one after the other. It reads the words afresh for each, never gives a row's number again, and the numbers go with their row.
- **Found by the tools' own tests, which hadn't run on the new memories yet (135 cases, 7 failed):** the oracle (MEM §9.6) read columns that migration 0006 dropped. With the new ones it holds: a trimmed file has the memories of a replay up to the cut, and the third goes with the version that wrote it. The five others are C11's probes, below. And the command took C11 for the new set of talks, since both say `kind = "memory"`.
- **A memory came back for every line, whatever was said.** Without the search model, all 20 of C11's prompts, "Do you remember my name?" among them, held the castle's lord under "You remember of this:". A memory counted as kin to the line when it shared a key with the whole situation. In a trial without those keys it came back for the two lines that ask about him and for none of the other 18, by their words alone.

### y1.211 A no that was kept as a yes

`2026-12-27` · FACT for the code at fd4a47462 (each shown by a case or a trial on invented talk) · `#memory` `#llm` `#knowledge` · refs: 0023 §5; WHY 2100, 2101; test/answer-no; K1314, QY291

- A memory of the Tarnished that cites the character's own line ("Sixty runes, when you have them.") takes the Tarnished's next line beside it where that line agrees. **One word was enough to agree, wherever it stood:** nine answers that refuse or say nothing passed for a yes, "nah im good", "sixty runes is robbery" and "i will kill you" among them, and the debt was kept as the Tarnished's word.
- **The answer to a talk's last line could come from the next talk.** One job may read two talks, and its lines stood in one row with nothing between them, so a greeting ("Aye, evening.") answered what had been asked the time before.
- The reading that is offered: a word of refusal always wins; "will" counts as "I will" with nothing or a payment after it; good, right, fine and done count in the shortest answers alone; a line that opens a talk answers nothing. It errs to the other side: "no problem, I'll pay" is no yes, and that debt is lost.
- **Players type without marks.** "any news kale" and "any news please" find no talk of the land, where "Any news, Kale?" does: a word that must end its sentence needs to know what players hang on behind it.

### y1.212 No fixed bound parts small talk from a line about something, a bound that moves with the line does it twice as well

`2026-12-27` · FACT for the measures below (bge-small, the recall sets, 1,873 lines of the test talks); a trial outside the code · `#memory` `#recall` · refs: 0023 §4, §5.4; WHY 2094, 2102; O283; K1322, QY292

- **The question:** "Good morning." or "How much is that?" lies as near to some memory (0.58 in the middle of 33 lines) as a line about something lies to the right one (0.64 in the middle of 150). A higher bound takes right ones and wrong ones alike.
- **What parts them:** a list of 66 everyday lines (prices, weather, the way, who are you, farewells). A line's own bound is the larger of 0.53 and the mean of its three nearest everyday lines less 0.08.

| Right memories lost, of 133 | Stray ones for 33 idle lines, fixed bound | Moving bound |
|---|---|---|
| none, as today | 175 | |
| 1 | 159 | 84 |
| 4 | 138 | 60 |

- **The fair test:** lines from the test talks, which the list was not made from, bring 3.83 memories each instead of 4.85, and those of six words or fewer 2.69 instead of 4.08. For long questions about the land it gains little more than a fixed 0.55.
- **Tried and worse:** how far the best memory stands above the others (four ways), numbers with their mean taken off, memories that lie near to everything, a direction learned from half of the lines, and a longer list with 100 or more questions about the land.
- **Not settled:** the margin of 0.08 is bge-small's own, and another model needs another. Half of the list gives half of the gain. Whether stray memories do harm in a reply is a question to the models (pack m3).
- **Courtesies as people type them** ("ty", "hiya", "goodnight", "ok bye", "hello?") were no courtesies to the reading of fd4a47462: 47 of 64 tried lines passed it by.

### y1.213 Each text needs a bound of its own, and shared words a floor that only a name goes under

`2026-12-27` · FACT for the measures (bge-small, tests/recall, the first eight); built and tested on `test/everyday-lines` 2a00ed234 · `#memory` `#recall` · refs: y1.212; K1323, K1327; ESQ58, QS80, QS81, QY294

- **The line and "the line with the one before it" are asked for separately.** Where both are held to the line's own bound, short follow-ups lose their thread, as "Tell me more." is an everyday line: 938 of 1,404 found, against 1,067 with the fixed bound. With a bound for each text: 1,087.
- **110 everyday lines do better than 66:** the test talks' lines bring 3.42 memories each instead of 3.83, with as many right ones kept.
- **What was left came by shared words** (Engine Support's finding). "Good morning." brought five memories with "morning" in them, whatever their numbers said. So a memory that only shared words bring must come near the net's fixed bound too.
- **That floor alone loses people.** A net can't place an invented name. Of 200 lines about invented people that found their memory at 510 memories, a floor 0.05 below the bound loses 5, one at the bound 28. A name is therefore let through: a word with a capital amid a sentence of the memory, or a sentence's first word that no memory writes small. Then none of them is lost.
- **Floor 0.05 below, or at the bound?** At the bound the strays at 510 memories fall to 109 instead of 147, and one more right line is lost ("Any news of your boy?"), which is under the bar that tests/recall had. Taken: 0.05.

| Memories | Right, of 150: before, now | Strays for 33 idle lines: before, now |
|---|---|---|
| 110 | 140, 139 | 142, 60 |
| 510 | 132, 132 | 231, 147 |

- **A caution:** the margin, the floor and the bars were chosen on the same 183 lines. Real talk may do a little worse.
- **A pitfall:** the search model's file is kept once for all build folders. Two branches whose files differ make it anew in turns, 133 MB each time. A folder of its own by `EN_SEARCH_ROOT` ends that.

### y1.214 A shop's grid of pictures: the low icons are enough, and a hundred take two seconds at most

`2026-12-27` · FACT for the sizes and the times named; LIKELY for all kinds of goods · `#devkit` `#images` `#graceui` · refs: y1.76, y1.86; proposal 0024 §6; K1330, QY295; en-0088

- **Size:** all 200 icons that were opened are squares, 1,024 pixels a side in high quality and 512 in low. Every 30th pack was opened, so a kind of thing with another size would LIKELY have shown.
- **Reading:** on the owner's PC the keys, the lists, 200 icons and 200 characters' packs took 2.8 s together. An icon takes 14 ms at the very most.
- **Unpacking and making smaller to 256 a side,** here on one processor: 6 ms from the low picture, 17 to 19 ms from the high one. So 40 icons take 0.8 s at most from the low pack, 100 take 2.0 s. Kept in memory they are 256 KB each.
- **Not known:** how many goods a shop holds, the order and the tabs. The devkit reads no data table and DataPiler has none of the shops. EldenNet's own look at that table in play can tell.

### y1.215 What a person's list holds: every way through the script at once, and a second reader as the judge

`2026-12-27` · FACT for the invented scripts; LIKELY for the game's own, of which none was read this way yet · `#devkit` `#talk` · refs: 0013 §25; O285; proposal 0024; y1.176; K1344 to K1351, QY298, QY299

- **Going one way isn't enough.** `next_lines` halts at the first thing it doesn't know, so it can't say what a list holds. The new walk takes every way, and carries what isn't known along as a condition. Two opposite answers cancel out where their ways meet: a greeting that only some players hear doesn't make the list behind it unsure.
- **Two readings of one script check each other.** Wherever the older one comes to a choice, the new one has to have those answers as sure rows. Scripts made up by chance found what my own examples hadn't: a pointer without a value, an answer asked for by a branch within a branch, a list that goes up behind the state that asks about it, an answer that goes back to the beginning and is met there by a line, and lists that a state puts up and asks about at once.
- **A pitfall:** the pointer without a value crashed with one compiler's plain build alone. The sanitizers of both compilers passed it, since their memory happened to hold a zero there. Clang's memory sanitizer would tell, but needs its own standard library.
- **Leaving is told by what it does.** The entry that only takes leave does what closing the list does. So no words have to be known for it, in no language.
- **A list can be put up, taken down and put up anew** before anybody sees it. Only one that a state asks about counts.
- **Faults put in on purpose:** 35 in the walk as it stands, all caught. Eight had got by at first: seven have a case now, and the eighth showed a line that did nothing, which is gone.
- **Time:** 5 ms for a person with 60 rows and ten states behind each.

### y1.216 A row called sure that wasn't: what a comparison can't show, the same reading asked twice can

`2026-12-27` · FACT for invented scripts · `#devkit` `#talk` `#method` · refs: 0013 §25.3, §25.4; y1.215; QY300; K1353

- **The gap in y1.215's tests:** the older way of running a talk goes one way only, so it shows a row that is missing and never one too many. A row too many is the worse fault here: EldenNet would let somebody offer what the game doesn't.
- **The second check needs no judge.** A script is read once with some flags unknown and once for each way these may turn out. A row that was sure has to be sure in all of them, and no row may come up that the first reading didn't tell of.
- **What it found in the walk that I had already pushed (3fba74030),** all mended the same evening:
  - Asked for the same thing a second time after a wait, the walk forgot what the first asking had needed. Somebody who shows a row with an item and also without it, but only to those who came in with it, had a "sure" row. An event script is right to forget it, since only the end counts there. A list hangs on the whole way.
  - A state that only a way back leads to, as the flags stand, was never gone through. Its rows were missing.
  - Something chosen on one of two ways counted as chosen on both.
- **How rare:** 258 of 800,000 comparisons before, 32 after, in 8 of 100,000 scripts. In 2 more a row is told only once the flags are known; I haven't looked into why. Both are in §25.3.
  - Later (2026-12-28): asked the way EldenNet asks (with the flags the last reading needed, until that is nothing new), the list was the one with every flag known in each of 754,836 comparisons over the same 100,000 scripts, after three readings at most. So nothing that §25.3 names as left over comes from a flag; it can only come from what is no flag. It stands as a test (`test/persons-list`). The scripts are made up: the game's own may need more readings.

### y1.217 Rogier's first errand: 11109505 is the best guess, and D waits for it; Fia's talks were never read

`2026-12-28` · FACT for what the scripts set and ask (en-0081, en-0082, en-0084; game 2.7.2.0); LIKELY for what a flag means · `#devkit` `#datapiler` `#talk` `#quests` · refs: Lore's 71; DP52, DP53, DP54; y1.68

- **What Lore asks:** which flag stands for `rogier.mark_sought`, and whether Fia's map (`fia.clue`, 400334) waits for it.
- **In Rogier's talk of the Hold** 11109505 is the first of his steps in stage 3907. 11109506, his second errand, can only be set with 11109505 set. It needs 11109529 as well, which neither of his scripts sets: LIKELY that the print is carried.
- **Both of D's scripts ask 11109505** and set 11109623 and 11109621 further on. So D has something to say once Rogier has got that far.
- **LIKELY 11109505 is the first errand told.** One thing speaks against it: 11102750 is set right after it, and D's 11102770 looks like the same kind of flag, for the first talk in the Hold. 11109505 could then mean no more than that they have spoken there. Without it the talk goes on by 10009616, or by 11109530 where that is clear.
- **Fia's two talks (322001110, 322011203) aren't read.** en-0109 asked for them, but its list was full and left them out.
- **en-0123** (DP52, DP53, DP54; numbers only, no Smithbox) asks for both: every flag of her talks, and what stands before 48 flags of hers and Rogier's, 11109505 and 11109529 among them. It passed the check here. It waits beside en-0121 and en-0122 for a run that is needed anyway.
- *Later (2026-12-28, the same hour):* two sentences above say too much. 11109505 isn't shown to be the first of his steps: the list is in the order of the script, not of play, and 11109530 stands before it there. What is shown is that 11109506 needs it. And of his two scripts one alone was read whole: that one doesn't set 11109529.
- *Later (2026-12-28, en-0123):* the guess was wrong, see y1.218. 11109505 only says that the two have spoken in the Hold.

### y1.218 Rogier asks for the mark at 11109527, and Fia's map waits for it; the two gaols' prisoners have their names

`2026-12-28` · FACT for what the scripts set and ask and for the names' answers (en-0121, en-0123; game 2.7.2.0); LIKELY for what a flag means · `#devkit` `#datapiler` `#talk` `#quests` `#lore` · refs: y1.217, y1.197, y1.198; Lore's 71; DP38, DP52, DP53, DP54

- **What 11109505 is:** set in 3907 at Rogier's first talk in the Hold if 10009616 is set, which his talk in the castle sets; otherwise 11109530 comes first and 11109505 at the talk after it. Nothing else is asked. So it stands for being acquainted, not for an errand.
- **`rogier.mark_sought`: 11109527, LIKELY.** Three things speak for it:
  - The Hold's event 11100750 waits for it, and only then sets 11109529.
  - 11109529 is what his talk needs before 11109506, his second errand. So the game looks for the mark only once he has asked for it.
  - It closes one of the entries of his list (11109508), as 11109521 closes another (11109512).
- **Fia's map (`fia.clue`) can't come before Rogier has spoken, LIKELY.** Her talk opens six entries (11109021 to 026). Two (023, 026) open only with 11109521. For 024 the script asks 11109527 just before, and 025 comes right after, so LIKELY both hang on it. Rogier's talk sets both flags, and no other talk that was listed so far does. The other two ask her own step 11109008, or 11109625, the dagger.
  - Not seen: which entry hands over the map, since a step that gives something isn't read. 11109024, the one behind 11109527, fits best.
  - She asks 11109505 nowhere.
- **Both of her scripts are alike:** the same 118 steps in the same order.
- **The Royal Grave Evergaol's prisoner** (bar 903600520 of y1.198): the name holds "onyx lord", and not "alabaster lord".
- **The Weeping Evergaol's prisoner** (bar 907100520 of y1.197): the name holds "zamor" and "ancient hero".
- **An empty answer from Smithbox (METHOD):** en-0121's first run got 0 rows of a param with 7,045; the second, some seven minutes later, got them all. DataPiler took it for an empty param. From its next version it stops there and says what to do (S141).

### y1.219 Why no talk ever came to a line: "is it done?" was read as yes while the called part was still at work

`2026-12-28` · FACT for the owner's log (prealpha.21, three talks with Kalé) and for the invented talks; LIKELY for the game's own until the next play · `#devkit` `#dialogue` `#talk` `#method` · refs: y1.144, y1.149; 0013 §20.9; O264, O267, O285; K1374, K1375; `test/call-status`

- **What the log showed:** with all 37 flags of Kalé's talk known, the run came round four times out of four, with no line and without asking for the talk's key. The talk wasn't spent: the game itself said 13 and 7 lines in the later talks.
- **The cause:** two bytes of the scripts' words had their meanings wrong. 0xb9 is how the called machine stands (still at it, or the number it came back with); 0xba only stands for "still at it" and is what 0xb9 is held against. The reader had 0xb9 as a yes or no and 0xba as the number, so "is it done?" was yes in the step in which a part was called.
- **What it explains:** that none of 365 scripts came to a line or to the key in `en-0110`, `en-0113`, `en-0114` and `en-0117`, whatever the flags and answers were. §20.9's "what is left is LIKELY flags" is wrong.
- **What was not wrong:** the lists of flags (DP52 to DP54). What hung on a called part was told as "either way", which is less than could be known and never false. So the findings on Rogier, Fia, D and Kalé stand.
- **What it teaches (METHOD):** when every script fails alike, the fault is in what they share, and that is the reading of the words, before the flags and the answers. A lead for each byte needs its own test on the game's scripts: "is it done?" stands in nearly all of them, and one count of what 0xb9 is held against would have told on the first day.
- **Checked:** an invented talk in the frame of ER03 §2.1 comes to the key and says its lines; with the old reading it comes round. All of the reader's tests pass, the fuzz words and seeds have the right bytes.

### y1.220 What Kalé's talk sets and asks (en-0122)

`2026-12-28` · FACT for what the script sets, clears and asks; what a flag means is LIKELY · `#devkit` `#datapiler` `#talk` · refs: y1.217; DP52, DP54; Lodestar's 71 and 72

- **His list is made anew at each visit:** five flags of his own block, 1042369319, 320, 321, 322 and 325, are cleared and then set as they hold, LIKELY one for each entry that not everybody sees. An entry that is always there needs none.
- **What each waits for:** 319, 321 and 322 have questions about four flags before them (1042362714, 1042369313, 315 and 317), 320 and 325 about four others, two of them of another block, 1045379205 and 206. Those two are LIKELY what he is asked about: the howling in the ruins and who howls there.
- **For EldenNet:** no list of these numbers is needed. The reading of lists (O285) follows the same questions in the player's own script, and the flags' state comes from play.
- **Later (2026-12-28, Lodestar 74, its round 66; FACT for one play):** his list had five lines, and of the five flags one alone was set, 1042369321. That fits four entries that always stand and one that waits for a flag. Whether `own_list` says the same
  is still to be seen, in a package with the mend of y1.219.
- **Later (2026-12-28, Lodestar 74, a lead):** the menus' memory has a second place for the number of what was chosen, and it serves a list and a question inside a talk alike: 1 at his shop's entry, 0 at leaving, 2 at the second answer of a
  question, twice. The scripts agree as far as en-0110 goes: a choice from a list is held against 1 in 161 of 161 scripts, against 2 in 131 and against 0 in 10; a question in a box against 1 in 15 of 42, against 2 in one.
- **Later (2027-01-01, K1464 and K1466, the owner's round with prealpha.24; FACT for that round):** `own_list` says the same as the screen. Six entries were read, five of them sure, and five lines stood there, all eight times.
  The sixth hangs on a question that the reader can't answer, and with five lines on the screen it wasn't there. Until `feat/support` 05adde23f that one entry kept the whole list from being chosen from (O286); it doesn't any more.

### y1.221 The mend brings the talks to the key, and most of them back to it without a line (en-0124)

`2026-12-28` · FACT for the counts (en-0124; game 2.7.2.0, 365 scripts, 13 s); the cause is open · `#devkit` `#datapiler` `#talk` `#dialogue` `#method` · refs: y1.219, y1.144; 0013 §20.9; DP58; O264, O267; QY322, QY323

- **What changed with the mend of y1.219:** 276 of 365 scripts come to where they ask for the talk's key; before it was none. 33 questions have an answer while nothing happens, and none changed when they were tried together.
- **What is left:** with the key pressed 8 scripts say a line and 7 stop at a choice. 263 come back to the key without a line with all flags clear, 218 and 219 with one flag in eight set. With most flags set they never come to the key at all.
- **What it isn't:** an outer machine that takes the key away. None of those that wait asks for it.
- **What it doesn't say (METHOD):** I first told Engine "so the flags aren't it" and took it back within the hour (QY323). Seven settings, the same for every script, show nothing about a talk that wants one flag set and three others clear. A count that finds nothing says
  as much as the settings that it tried.
- **What comes next:** en-0125 looks for the flags and answers with which each silent script speaks. Where flags alone do, the reading is right and play has the true ones; where one answer changes many, that lead is wrong. The search was held against an exact solver on
  made-up talks and found a line in just those that have one.

### y1.222 No flags and no answers bring a line: a step behind the key that nearly all scripts share is misread (en-0125)

`2026-12-28` · FACT for the counts (en-0125; game 2.7.2.0, 365 scripts, 54 s); the conclusion is LIKELY; which step it is, is open · `#devkit` `#datapiler` `#talk` `#dialogue` `#method` · refs: y1.221, y1.219; 0013 §20.9; DP58; O264, O267; QY324, QY325

- **The counts:** 263 scripts come back to the talk's key without a line. None of them says one with other flags alone, and none with one answer or more changed too: 74,592 runs. 87 were tried to the end, 176 were given up at the limit. The key pressed later, and a talk
  asked for again without an end, bring none either.
- **What they do on the way round:** they call a machine and it comes back (263), and 255 switch the talk's camera. No flag is set and no line is spoken. So the run comes into the part that every script shares, and leaves it before the talk's own part does anything.
- **What it says (LIKELY):** a step in that shared part is read wrongly. Were it the talks' own conditions, some of 263 talks would have found a line.
- **What it doesn't say:** which step. The count tells what is asked on the way round, and not at which place the run could have gone on and didn't.
- **What comes next:** en-0126 (DataPiler 0.2.80, reader devkit.31). The reader draws a map of all ways through a script, on which only what can't be for somebody near and well is shut, and finds the place nearest to a line that the runs come to. Of that place it counts
  which question the way on asks and whether it held, which way was taken instead, and what the machine called there came back with. Counts alone, as DP58 has them.
- **A gap in the fuzzing, mended:** the counts' fuzz target never came to the search behind the key. It had no seed in the game's own frame, and a run's work was spent before. It has two such seeds now. 95,780 runs with them found nothing (58,663 and 37,117).

### y1.223 The talks' lines lie in numbered parts that no call leads to, and the reader passed them by (en-0126)

`2026-12-28` · FACT for the counts (en-0126; game 2.7.2.0, 365 scripts, 54 s); what the parts are is LIKELY until en-0127 shows lines · `#devkit` `#datapiler` `#talk` `#dialogue` `#method` · refs: y1.222, y1.221; 0013 §20.9; DP58; O264, O267, O285; QY325, QY326; K1400

- **The counts:** as before 263 scripts come back to the talk's key without a line. For all 263, over all their runs, the map of ways through the script has no way at all from where they come to a line, even with nothing shut on it.
- **The cause (LIKELY):** a script has numbered parts, machines that no other machine calls. The frame that 320 scripts share asks whether there is a part of a number (question 203), begins it (step 119) and waits until the part says that it is over (step 120; question
  202 tells the one that was over last). The reader answered 203 with "no", a lead that was written as "somebody idle gets 0" and never borne out.
- **What bears it out:** 119, 202 and 203 stand in the same 320 scripts; 120 stands 984 times in 302, each time with another number; with 203 answered "yes" 279 scripts come to a place that asks 202 alone.
- **O285 has the same fault:** the reading of a person's own list begins at the same first machine. In prealpha.22 `own_list` LIKELY tells no entries, or too few, for whoever has the list in such a part. It tells nothing wrong.
- **The mend:** both readings begin the parts (`TalkNow::parts`). The invented frame of the tests has its talk in such a part now. 1,000 random talks and more offer the same alone and begun as a part, 3,000 say the same, and in scripts that begin parts at random no
  choice that a run comes to is missing from the lists.
- **METHOD:** a question that is asked with a number of its own needs that number looked at before its answer is taken for a constant. And a step that is held to tell nothing, as 119 and 120 were, isn't done with while nobody knows what it is for.
- **Later (2026-12-28, en-0127):** borne out: 126 scripts say a line with the key pressed, where 8 did (y1.225).

### y1.224 The falls of 19 guardians of caves, tunnels, catacombs and ruins (from en-0067)

`2026-12-28` · FACT for which flag a map's fight sets (game 2.7.2.0), LIKELY for which place a map is · `#devkit` `#flags` `#lore` · refs: en-0067, y1.56, y1.114; ER05§7; DP43; asked by Lore (77)

| Place | Map | Flag |
|---|---|---|
| Groveside Cave | m31_03 | 9233 |
| Limgrave Tunnels | m32_01 | 9261 |
| Highroad Cave | m31_17 | 9235 |
| Murkwater Catacombs | m30_04 | 9204 |
| Stillwater Cave | m31_04 | 9236 |
| Academy Crystal Cave | m31_06 | 9238 |
| Raya Lucaria Crystal Tunnel | m32_02 | 9262 |
| Road's End Catacombs | m30_03 | 9206 |
| Cliffbottom Catacombs | m30_06 | 9207 |
| Gaol Cave | m31_21 | 9243 |
| Sellia Crystal Tunnel | m32_08 | 9267 |
| Minor Erdtree Catacombs | m30_14 | 9214 |
| Altus Tunnel | m32_05 | 9265 |
| Old Altus Tunnel | m32_04 | 9263 |
| Writheblood Ruins | m60_40_53 | 1040530800 |
| Wyndham Catacombs | m30_07 | 9212 |
| Yelough Anix Tunnel | m32_11 | 9268 |
| Giants' Mountaintop Catacombs | m30_18 | 9218 |
| Giant-Conquering Hero's Grave | m30_17 | 9217 |

- **Which map is which place (LIKELY):** the model in the bar's number is the foe that the place's page on the wiki tells of; the number of foes with a bar is right (one crystal being in the Raya Lucaria tunnel, two each in the Academy's cave and the Altus Tunnel); and the 9200s stand in the order of the lands. The bar's name was asked for 9261, 9263 and 9268 alone, and held.
- **The Writheblood Ruins rest on less:** the model and the square of the map. That foe sets its own number and no flag of the 9200s, as most of the open land do (y1.56).
- **The Perfumer's Ruins have none:** no script shows a bar there or sets a flag for a fall. Its guard is LIKELY an ordinary foe, who comes back after a rest.
- **Under DP43** these stand here because Lore's lines on what is left in each place are to use them. The other fights of en-0067 stay out.
- **Later (2026-12-28, asked by Lore in 78):** four more, by the same reading and as sure: the Perfumer's Grotto 9241 (m31_18, two foes with a bar), Dragonbarrow Cave 9244 (m31_10, two), Earthbore Cave 9231 (m31_01) and the Consecrated Snowfield Catacombs 9219 (m30_19).

### y1.225 The talks come to their lines: 126 instead of 8, and those that were given up piled up a part (en-0127)

`2026-12-28` · FACT for the counts (game 2.7.2.0), LIKELY for the cause of "too long" · `#devkit` `#datapiler` `#talk` · refs: y1.223; 0013§20.9; DP58 (S144, S145)

- **The counts, with the talk's key pressed and every flag clear:** 126 of 365 scripts say a line (8 before), 95 come back to the key silent (263 before), 45 stop at a list or a question. Of the 984 numbers that step 120 says are over, 983 are parts of the same script (machines that no call leads to), and step 119 is handed the numbers of 980 such parts.
- **The silent ones want other flags:** 73 of the 95 speak with other flags alone, 72 of them with one changed. For none did an answer to a question have to change, so the leads for the questions hold.
- **50 are given up as "too long"** (167 where somebody only stands near). LIKELY a part that is begun again while it is out was put on top of itself, up to the limit of 24. In an invented script it is so.
- **The mend:** one part at a time for each machine; every machine takes its step before the first takes another; time goes on for a part while the script goes round beside it. en-0128 counts again, and tells of each halt what there was too much of.
- **METHOD:** a limit that is reached has to say which one it was. "Too long" alone left five causes open, and a run on the owner's PC was spent without telling them apart.
- **METHOD:** the header that explains a table had two of its numbers the wrong way round ("too long" and "odd"), and only the code showed it. The meaning of a number belongs in one place, or in a test that holds the two together.
- **Later (2026-12-28, en-0128):** FACT: none is given up as too long any more, neither at the key (50 before) nor standing near (167 before). 128 say a line at the key, 45 stop at a list or a question, 95 come back silent, 74 of which speak with other flags alone. 113 never come to the key (115 before), and the counts don't say why.
- **Later (2026-12-28, for Engine's K1408.3):** a list that stands in a part which is begun again at every turn is read the same as one that stands alone, and the next lines come to it and past it. Before the mend the list was read right too, and the next lines were given up. Two cases on `test/list-again` hold it.

### y1.226 Which bodies have the game's own steps for a turn: the reader can look now (DP66)

`2026-12-28` · METHOD, and SPECULATION for where the files lie until en-0129 is back · `#devkit` `#datapiler` `#turning` · refs: 0013§26; DP66 (S146); O261; asked by Lodestar (76, 77)

- **Why:** in the owner's test Varre's feet slid as he turned, and the owner's words were "Look for real steps". Lodestar saw ten kinds of body turn with steps in play, by the numbers 5010 to 5013. Whether the ordinary human body has them, by those numbers or in one of its sets, stands in its files alone.
- **What was built:** two questions of the reader (interface 27, devkit.34), two steps in DataPiler 0.2.83, and the job `en-0129-dp66` with Lodestar's 27 bodies and 56 numbers and EldenNet's 417 rows.
- **METHOD:** every place and layout is a lead from memory, so each has a count beside it that can say no. A body whose files aren't found is told apart from one that lacks the movement: without that, a wrong path would have read as "this body can't turn".
- **METHOD:** the first trial of the job with the real library ran on an invented game that has no movements, and passed with nothing found. It shows only that nothing breaks. `tools/realcheck.py` now writes two bodies and three steps into that game, and both tables come back with them.
- **For Lore's question about people who sit (79):** the second table also tells which movement a map's script gives our people as they stand there. Whether the placing in the map's data has one of its own is not read, and would be a new question.
- **Later (2026-12-28, en-0129, game 2.7.2.0):** every lead held, so it is FACT now where the files lie: all 27 bodies read, 9,797 of 9,797 movements with their name's number, 662 tables without a fault, and all 79 movements found say how long they last. What came out is y1.227 and y1.228.
- **Later (2026-12-28):** the owner's log left out two of the job's lines, since a word in them is also a name in the game. Nothing was lost by it: the table holds the rows. Which word it was can't be told from here, so both lines are to be worded anew with DataPiler's next version.
- **Later (2026-12-28, en-0130):** it was "body", LIKELY: the one word that every lost line holds and no kept line does. The check looks inside words, so "somebody" is lost with it. The new wording in 0.2.84 kept the word, and so did the new step's own counts: 30 lines of en-0130's log are lost by it.

### y1.227 The human body lacks the four steps by which other bodies turn; the game's own scripts turn it without any (en-0129)

`2026-12-28` · FACT for what the files hold (game 2.7.2.0), LIKELY for what the four numbers mean · `#devkit` `#datapiler` `#turning` · refs: DP66; 0013§26; O261; y1.148; Lodestar 77

| Has | Bodies |
|---|---|
| 5010 to 5013 | 2010 (Blaidd), 3200 (Kalé and the other merchants of his people), 3670 (Albus), 3950 (Rya in her own shape), 4110 (Boc), 4490 (Alexander) |
| 5000 to 5003 alone | 100, 2030, 2031, 2110 (Gurranq), 3170 (Latenna) |
| none of the twelve | 0, 1000, 2050, 2160, 2170, 3451, 3665, 3666, 3710, 3720, 3730, 4491, 4604, 5330, 5910, 6091 |

- **The human body, 0,** has 282 of EldenNet's 417 rows. It has 5000, 5001 and 5002 of half a second each and no 5003, which is LIKELY something else. None of 5010 to 5013 is in its first set or in any of the ten sets that Lodestar named.
- **How long they last:** 5010 and 5011 are always alike, 5012 and 5013 too and longer (3200: 1.0 s and 1.5 s; 4110: 1.5 s and 1.7 s; 4490: 1.7 s and 2.0 s). LIKELY a quarter turn to each side and a half turn to each side.
- **What the game itself does with a human body:** in 33 steps of the maps' scripts one is turned. Seven of these turn somebody to the player, each while a movement of that person's own plays: Varre 523010020, Hyetta 523100035, Rya 523130030 and 523130130, Sellen 523160012, Fia 523220079 and 523220266. All seven had a pose of rest before, so LIKELY they turn as they get up. The other 26 turn summoned helpers to a great fight, with no movement (12), or with one that only they have (14).
- **What this doesn't say:** whether the human body has steps for a turn under other numbers. Twelve numbers were looked for, and its files hold thousands. D's half turn (first-writes §2.1) is one, made for his scene. Which movements turn a body stands LIKELY in their files; reading it is DP67, a question to the owner.
- **Later (2026-12-28, en-0130):** it has steps for a turn, under other numbers: y1.229.
- **METHOD:** the first messages about this (QY335, Lodestar 88, and a message to the owner) said "it has none", which is more than was looked for. "Not found by these numbers" and "not there" are two things, and the first has to be told as the first. Put right the same hour.

### y1.228 What a map's script says of how people rest: a number that means something only with the body's set (en-0129)

`2026-12-28` · FACT for the scripts' numbers, LIKELY for the rule · `#devkit` `#lore` `#turning` · refs: DP66; O261; Lore 79; Lodestar 78

- **The rule (LIKELY, three of three):** the number that a human body shows in play is its set times a million and the script's number: Varre 320090100 and the script's 90100, Kenneth Haight 337090101 and 90101, D 335090105 and 90105 in one of his rows.
- **So the script's number alone tells no pose.** 90100 is Varre, who stands, and also Edgar and Irina, who sit. 100 of the 282 human rows get such a number from a script, 90100 to 90108.
- **The same person with the same number in another place rests LIKELY the same way:** Patches 523090038 (on the ground) and 523090020, 032, 110, 132 and 310; Kenneth Haight 523210010 and 014, 110; Varre 523010010 and 020; Nepheli 523340179 (kneels) and 020.
- **The placing in the map's data isn't asked for** (DP67 not raised): a number there would lack the set as the scripts' does, and what is seen in play has it.

### y1.229 The human body does have steps for a turn: a quarter and a half to each side (en-0130)

`2026-12-28` · FACT for what the files hold (game 2.7.2.0), LIKELY for whose steps they are · `#devkit` `#datapiler` `#turning` · refs: DP67; 0013§27; O261; y1.227; y1.148

| Human body, 0 | Turns | Ends away | Lasts |
|---|---|---|---|
| 26001, 26011 | a quarter, to one side and to the other | 0 | 0.67 s |
| 26021 and one more that does the same, 26031 | a half, to one side and to the other | 0 | 0.73 s |
| 26250 and six more that do the same; 15026250 and 16026250 nearly so | a half | 0 | 1.3 s |
| 3026050 and six more that do the same | a half | 0.47 m | 0.73 s |
| 335090202 (D's own), 341090204, 342090307 | a half, a half, 41 degrees | 0.1 to 0.24 m | 7.0, 9.0 and 5.3 s: LIKELY parts of scenes |

- **These are all that were found** among 7,953 files: 24 that turn it by 20 degrees or more and end less than a metre away. How many files couldn't be read clearly isn't known, since the log's lines with these counts were lost (y1.226), so there may be more.
- **26001 to 26031 are LIKELY the player's own quick turns.** The player and human people share body 0, and set 0 is nobody's own. The numbers of those that do the same as another aren't told, only how many there are. What they look like on somebody who rests in a pose of their own, only play can show.
- **What a talk names for a turn turns nobody by itself:** 90000, 60010 and 60560 (y1.148) hold no way of the whole body, and 90011 is another entry's. 5000 to 5002 hold none either, so they are something else on this body. So the game LIKELY turns its human people by its own program while such a movement plays, as EldenNet's first version does.
- **Other bodies** turn by a quarter with 5000, 5001, 5010 and 5011, and by a half with 5002, 5003, 5012 and 5013, one number for each side; the lower number of a pair is always the same side. y1.227's LIKELY is FACT now for the bodies read here. Melina's body, 2180, has 5000 to 5003 (0.7 s and 1.2 s) and none of 5010 to 5013. 2500 has all twelve from 5000 to 5023, 5710 has the first eight of these, and 6210 the first four. 3171 and 6291 have no movements of their own, and 3202 has no file.
- **No body has a step for less than a quarter** among these numbers, and none was found on the human one but the 41 degrees above. For a smaller turn there is nothing to play.
- **The reading holds:** the steps that were known beforehand, 2010's and 3200's, come out as turns of 90 and 180 degrees, eight each, within half a degree. All 64 movements whose length section 26 also reads last as long by both ways.
- **METHOD:** the list of words that a log line mustn't hold was guessed and not worked out, though the lost and the kept lines of en-0129 were at hand.
- **Later (2026-12-28, Lodestar 81; first-writes 9.7):** Lodestar searched nine recordings of play for 26001 to 26031, 26250 and 26050. Nobody near was ever in one, and neither was the player in the eight that hold the player's number. So whose steps they are stays LIKELY. Lodestar proposes no trial for now, only reading more first.
- **Later (2027-01-01, Lodestar 83; round 71):** 93 half and quarter turns of the player's own, from standing, walking and
  running, showed none of 26001 to 26031, 26050 and 26250: the heading jumps the whole way within 20 ms, in the number of
  standing, walking or running. So at the place that Lodestar reads they aren't the player's quick turns, and whose steps they are
  isn't known. A helper in a fight turned only within attacks, steps aside and runs.
- **Later (2027-01-01, en-0130 once more, DataPiler 0.2.85):** the same 129 rows, and the log is whole now. Of the human body's 7,953
  files 5,204 say how the body as a whole goes, 2,749 hold nothing of it, and none was unclear. 38 turn it by 20 degrees or more, and
  24 of them on the spot. So those 24 are all there are: the "may be more" above is settled.

### y1.230 A page's data over 256 KB isn't shown at all, and the Encyclopedia's list was on its way there

`2027-01-01` · FACT · `#pages` `#graceui` `#encyclopedia` · refs: O234; proposal 0015; GraceUI D250; B213; Grace's answer of 2027-01-01

- **The limit:** GraceUI refuses a frame over 256 KB, so the page would have stood empty, and EldenNet's log gave a status number alone. It now names the topic and the length.
- **What fills the list** is the search: 132 of its 203 KB are the records' open texts, which the page never draws. The rest is names, kinds, themes and regions.
- **Each word once** in a row makes it 162 KB. That loses nothing where each typed word is searched by itself, and loses typed phrases where the whole text has to stand as one piece. GraceUI did the second until 0.2.199 and does the first from 0.2.200, so EldenNet asks for the version as it runs.
- **Past the frame** the longest texts are searched by their beginnings alone, and no row is left out. If the book outgrows even that, the way is a page source: rows asked for a page at a time, and the search asked of EldenNet.
- **METHOD:** the check had been measuring more than the page can hold (every form of a line at once), which is why its bar had already been raised once. Before a bar is raised, look at what the measure counts.

### y1.231 A question inside a talk can stand in the list's window; whether its answers have words tells which call made it

`2027-01-01` · FACT for the two calls (the reader's rules), LIKELY for the window · `#devkit` `#talk` · refs: O285, O286; 0013§25; round 71; Lodestar 83

- **Seen (round 71):** Alexander's question, two answers, came in the list's own window and not in the one of its own that an earlier question had.
- **The two calls:** 17 hands over one text, the question's, and its answers are always 1 and 2, with no words. 19 with 20 hands over a text for each answer. So answers in words of the person's own are a list to the game too, and LIKELY the call alone decides the window.
- **DataPiler's counts don't say whose a question is** (DP58). EldenNet's own log does, once somebody talks to him with a build from `wip/b38`.
- **Later (2027-01-01, Lodestar 84):** the owner's picture showed two answers in words of Alexander's own, each another text. So his question is LIKELY made with 19 and 20, and EldenNet's matching takes it as it stands. Fia's question of round 66 came in the question's own window; which call made it isn't known, since the counts don't say whose a question is.

### y1.232 A list that the way doesn't lead to was trusted enough to choose from

`2027-01-01` · FACT (made-up talks) · `#devkit` `#talk` · refs: O286; K1431.3, ESR44, ESQ79, QY352; `test/box-in-list` 0b0d2fa7f

- **How it was found:** Engine asked for a hole in the plan to look for a plain yes or no in a list's window too. 20,000 made-up talks with 120,000 windows were played as a script would, and what EldenNet takes for certain (`whole`) was held against what stood there.
- **The plan's hole:** a plain question has always two answers, so each list of two lines that was read wrongly looks like one. Where the game shows a line less than the reader believes, in one list of six, 1,648 windows were wrong and certain, against 1,257 without the plan.
- **The larger one, in the code before it:** where the way is known and no list on it fits, the only other list with so many lines was taken, and called certain. But that shows that something was read wrongly. With the rule that such a one is told and never chosen from, 530 are left of 1,648. With plain questions in a list's window by hand as well, 275.
- **What it costs:** nothing of the right ones by the way's rule, and 5 in 100 by both with the plan (57,589 to 54,805), where the reader has everything. There none was wrong in any of the ways, as long as plain questions have a window of their own.
- **Not touched by it:** `features.game_answers` is off up to prealpha.24, and nothing chooses yet. The shares are of talks made by chance, not of the game's.
- **Later (2027-01-01, ESQ81, K1432):** Support held five ways against the same talks and took both rules whole for prealpha.25: 222 wrong and certain, against 285 with the way's rule alone and 802 as it was. Six in a hundred of the right ones are left to the player's hand.
- **Later (2027-01-01, ESQ81):** Engine Support took both rules whole for prealpha.25, and Engine agreed (K1432).

### y1.233 The 14 invaders and their three numbers; what calls them is asked in en-0131

`2027-01-01` · FACT for what the scripts ask (en-0076; game 2.7.2.0), LIKELY for the meanings · `#devkit` `#datapiler` `#quests` · refs: DP50, DP53; y1.117; Lodestar 85 and my 94

- **13 of them go by one form:** the map's start puts the body away. It comes out while one number is on (LIKELY: called) and two are off (LIKELY: over for this visit; beaten for good). The last alone keeps it away at the map's start too. Most are the block's 2181, 2182 and 0180.
- **Nerijus (1043370740) has three of his own:** 1043372715, 1043372716 and 1043379262. Yura beside him comes by 1043372717, only in his stages 3625 and 3626 and while the last two are off, and goes by 1043372718.
- **Each is a body of the map's own,** there from its start and switched on for the invasion, not one made for it.
- **Not known:** what sets the first number, and so whether the fall of an area's great foe ends an invasion, as the players' wiki has it. `en-0131` asks what sets or clears 57 such numbers and what is checked before (DP53). It goes to the owner with DataPiler 0.2.85, and `en-0130` again with it, for the counts that the log of 0.2.84 left out.

### y1.234 An invader's lasting number is set by his own map once he was called; what calls him stands in no step that sets a number

`2027-01-01` · FACT for the scripts (en-0131; game 2.7.2.0; 586 scripts read, none left out), LIKELY for the meanings · `#devkit` `#datapiler` `#quests` · refs: DP53; y1.233; Lodestar 85

- **The lasting number is set for all 14.** For the 13 of one form the same shared event does it, on the invader's own map: it asks that the
  first number is on and the lasting one still off, and no other number. For Nerijus it asks that 1043372714 is on and 1043372716 off, and not
  1043372715. What else such an event waits for, a fall say, isn't a number and isn't told. That it marks him as beaten for good stays LIKELY.
- **Nothing in the scripts sets the first number or the second.** 39 of the 57 numbers are set by no step that was read: every invader's
  "called" and "over for this visit" among them. LIKELY the game does it by itself, as the order that calls an invader is given to it together
  with both numbers. That is a lead from memory, and DP53 asks only for steps that set or clear a number.
- **So whether the fall of an area's great foe ends invasions isn't answered.** No such number is asked where the lasting one is set (here),
  nor at the body (en-0076). If a script asks it, then at the order that calls him. To look there is a new question, with an entry first.
- **Yura beside Nerijus:** 1043372717 and 1043372718 are set one after the other in one event. It asks 3620, 3625 or 3626, and 1043372714 on,
  and 1043372716 and 1043379262 off. So he comes only while Nerijus is there and not beaten.

### y1.235 The order of a shop's goods: a place from memory, and a count in play that says whether it can be trusted

`2027-01-01` · SPECULATION for the places, METHOD for the count · `#devkit` `#wares` `#method` · refs: O285; K1433, ESQ83, K1434; proposal 0024 §6

- **The question:** in which order the game's shop has its goods. The shop's rows name none, and nobody of ours had read a number for it.
  From memory, each thing's own row has one to sort by: goods +0x20, weapons +0x08, armour +0x04, talismans +0x1C. Two searches on
  the web gave nothing to hold that against. For the ashes of war no place is known.
- **So EldenNet finds out in play.** Once a session it looks at some 64 rows of each kind, sorts them by the number, and counts how often
  the sort of thing changes from one to the next. What sort a thing is of comes from elsewhere: the goods' group, the class in
  a weapon's number, a piece of armour's part, a talisman and its better ones. If the number is one to sort by, things of one sort
  stand together far more than by chance.
- **The rule:** half of the rows have a number, half of these differ, and the changes are at least half the way from chance to the
  fewest there can be. Of 150,000 tables made by chance 3 passed. Of 3,000 where each of 14 sorts stood in two places all did.
- **Where it holds,** the goods of a kind go by it. Where not, that kind stays in the table's order, as today. A wrong place that holds all
  the same does little harm: it still puts like with like.
- **How far it is:** built on `test/goods-order`, its own tests pass with GCC. In the stand-in game and in play it hasn't run yet.
- **In the log** are counts and places alone: `wares what=order`, and `what=across`, which has our tabs in the order of their middle
  numbers and tells whether one number goes across the kinds. A probe build also names up to three other places that would hold.
- **What can't be told from it:** whether the window goes by a group first. For that one picture of a merchant's "All" is needed.
- **Two counts looked at on the way** (K1434, a merchant's 18 rows): three rows where the number of pieces and the flag that counts them don't fit
  together. Three of the 18 never run out, and 15 do, so it can be either the three without an end that have a flag, or three that run out
  and have none. The log tells now which (`bare`). And the ashes' pictures: at the layout's place 39 of 44 numbers have one, at the next best
  37 of 62, so the layout's is LIKELY right (89 against 60 in a hundred).
- **Later, 2027-01-02 (Lodestar 92, package 79):** a merchant's whole page as its pictures show it goes tab after tab, as
  ours does: tools, keys, ammunition, shields, head, body, hands, legs, notes. So the window goes by a group first, and the
  number tells within a tab alone. That the numbers rise along each tab isn't held against the pictures: they stand in the
  owner's game alone.
- **Later (2027-01-01, QY357):** built whole on `test/wares-order` a42fd50d8, from Engine's nine shelves (K1436): the goods go shelf after shelf, kind after kind, and
  within a kind by the number where it holds. FACT for invented goods: in the stand-in game the order is found two seconds after the start, 40 rows of 8 sorts with 9 runs
  where chance gives 36. Whether the places are right in the real game, only a log of prealpha.25 tells. `test/goods-order` is the same work half done, and is over.
- **Later (2027-01-01, QY364, K1455):** FACT from the owner's picture of the first merchant's own page, "all items", 18 of 18: the game's goods go kind after kind
  as the inventory's own tabs follow each other (tools, lasting things with pot, kit and books, arrows, shields with the torch, head, body, arms, legs, notes), and
  what is sold out keeps its place. Whether the game sorts them so or the shop's own rows stand that way, one shop can't tell; either way it is our order. The nine shelves had
  broken that (notes behind the tools, arrows behind the shields): mended on `test/goods-by-tab` 88ab609ed, in wip/b39. The order within a kind is still open until
  prealpha.25's log stands beside such a picture.
- **A trap on the way:** books and notes look alike as small pictures, and were first told the wrong way round. What a picture shows is best told by the name under it; a public
  list of the merchant's goods, of 18 as well, gave the swap away.

### y1.236 The thin line between two sorts of things: where the game draws it, and a count in play that looks for the byte behind it

`2027-01-01` · FACT for where the line is, SPECULATION for the byte, METHOD for the count · `#devkit` `#wares` `#method` · refs: O285; K1451, QY364, QY366, QY369, K1458; y1.235

- **Seen in the owner's pictures:** on the player's own page for selling (its tools tab) a thin line stands between two sorts of things, and a new row begins after it. The first
  merchant's page has none: its 18 goods run on, five in a row (5, 5, 5 and 3). So our grid of wares is as the game has it, and the line is of use only once EldenNet
  shows the player's own things.
- **What is behind it:** LIKELY a byte in each thing's own row that says which things are shown together. That is from memory; its place isn't known for any kind.
- **How EldenNet looks for it** (`test/goods-apart` 31a501d7c, for prealpha.25, in a build that looks for places alone): once a kind can be put in order by its number, its 64 rows
  are sorted by tab and number. Then each byte of the rows is looked at in turn: how many different values it has, and in how many stretches they stand. One that
  says what stands together has hardly more stretches than values. A flag has too few values to tell anything (four at least), and the low byte of a number that
  differs from thing to thing has too many. The number's own four bytes are left out, for they hold by themselves.
- **In the log:** `wares what=apart of= by= place= rows= sorts= runs= chance=`, at most five for a kind, once a session: counts and places alone.
- **How it is known to work:** for the goods the byte that tells their sort LIKELY is among the five, and its place the layout already has. In the stand-in game the count named that
  one and no other. Of 499 tables with a byte by chance none was told.
- **What it can't tell:** two bytes that part the things alike are both told, and which of them the game goes by stays open. For the line that makes no difference.
- **On the way the fuzzer found** that the goods' sort leaned on the order from before: a kind that could no longer be put in order would have kept its old one. It can't happen in play. The shop's
  row is the last key now.

### y1.237 An entry that nobody can tell of is told by the number of lines on the screen, both ways

`2027-01-01` · FACT for the counts and the tests, SPECULATION for what the question asks · `#devkit` `#talk` `#method` · refs: O285, O286; K1464, K1468, ES264, QY378, QY379; 0013 §25.5; y1.220

- **The case:** the first merchant's sixth entry hangs on one question of the kind 47, in all thirteen lines of two rounds of the owner's. The reader has no answer to it. 72 of the 365 scripts ask that kind, always with five numbers, and all of them hold
  the answer against 1; 62 of these offer a list somewhere (en-0110). By the five numbers it may be whether the player carries something. EldenNet reads nothing of what the player carries.
- **It needn't be answered.** With as many lines on the screen as the list has entries, each of them is there. Support's mend of the same day (05adde23f) had the other half: with only as many as are sure, the open one isn't.
- **What stood in the way:** an open entry came from the reader without words, and one answer without words empties the whole list in the core. So with the sixth entry on the screen the chat box would never have opened at this merchant, for whoever gets that far.
- **Built** on `test/every-line` ef4cda3e9 (from 510c1a18a), for the package after prealpha.25: the words of every entry go through the pipe (messages version 18), and the shell passes an open one's on only where the count proves it.
- **Checked** with talks made up by chance, where what stands on the screen is known: 28,789 windows told, 21,050 of them to choose from, and each of these right. 5,074 entries were told by the number of lines alone.
  Nobody has seen such a window in the game yet: in the owner's log it would be an `own_list what=window` with one line more than `held`.
- **What the words brought with them (ESQ88):** lists were compared whole, so two that differ in the open entry alone became two once it had words, also where it isn't on the screen. Now only the lines that stand there are compared. That holds
  whichever talks the game has, so no count over its scripts was needed.
- **A trap on the way:** one kind of count row (kind of offer, kind of question, scripts) looked as if it said how many entries hang on a question. It says how many scripts have both. The reader's own header told; the figure was caught before it went out.

*Later (2027-01-01):* Engine took it (K1470), Support's cases with GraceUI are green on it, and it is in `wip/b41` since f8d744e8b, for the package
after prealpha.25.

### y1.238 Under Wine a program may be told to have ended with the code of a thread that ended beside it

`2027-01-01` · FACT for the counts, LIKELY for the cause inside Wine · `#method` `#testing` `#launcher` · refs: QY385, QY388; WHY§290; `test/launcher-end`

- **The case:** `launcher-steam-starts-it` was red once: exit code 0, while the launcher's own log had `finish exit=14`. Then green 90 times of 90.
- **Found** with the cheapest thing that ends the same way, a wrong option, again and again: 8 of 4,558 ended with 0 in place of 2. A case of 12 s gave nothing in 150 runs.
- **The cause:** the launcher's console is written by a thread that ends with 0 just as the process ends. A program of a few lines with 24 such threads was told wrong in 146 of 516 runs, and in none of 513 when it waited for them first. LIKELY Wine's process
  ends with the code of whichever thread is the last to go.
- **Only Linux sees it.** Asked from a program inside Wine (`GetExitCodeProcess`), the code was right in all 590 runs of the same program. So no player was ever told a wrong one. Our tests start Wine from Linux, and each that checks an exit code may
  fail so, seldom, and for any program with a thread that ends late.
- **The mend:** the launcher waits for its writer, once that has nothing left: none wrong of 4,201. With a console that takes no lines nobody waits, as before.
- **For the next such case:** a control that does nothing but end tells soon whose fault it is. And a seldom thing is looked for with a short program in a loop, not with the long case.

### y1.239 A page's place and its number may not come together: after a step both must have changed

`2027-01-01` · FACT for the trials, SPECULATION for the game · `#method` `#menus` · refs: O286; docs/ops/spikes/2026-12-28-a-key-for-the-player.md §11; QY386, ESQ93, QY388; `test/page-number`

- **What was read:** `goods_pick`, Support's pure code that leads the light to a good on the game's page and chooses it there. Nothing calls it yet, and nothing of it is in a package.
- **First reading (QY386):** five holes, four of them shown by a trial, all mended by Support the same evening.
- **Second reading, with a made-up shop of my own:** the number of the lit thing may come later than its place. Two looks 60 ms apart were to tell, and one frame can last longer than that. With numbers up to 120 ms late 8 of 60,000 rounds chose the good beside
  the wanted one, where a good that we leave out had made the false pair fit, and 2,242 shut buying for the run. Whether the game's number is ever late, nobody has seen.
- **No clock is needed:** the late number is always the one of the place before. So while it is that one, and stands on the page once, the light is still on its way. None wrong and none shut in 300,000 rounds, with numbers up to 400 ms late.
- **Two made-up shops found different things.** Support's had looks with a false pair, mine had numbers late by a time. Whoever writes the code also writes what they thought of into its shop; a second one by somebody else is cheap.

### y1.240 After the camera was turned, the first look may still show the light where it was

`2027-01-01` · FACT for the trials, SPECULATION for the game · `#method` `#menus` · refs: O286; GraceUI's D540; QY389; y1.239; `test/late-light`

- **What was read:** the picker that answers the game's own list for the player (`line_pick`, `line_taps`), in the package the owner plays since prealpha.25; with the method of y1.239, a light that the game shows later than it moved.
- **The hole:** while the player turns the camera under our box, the mouse moves the light too. When the turn is over the picker believed the first look. With a light shown 17 ms late another line was chosen in 35 of 30,000 made-up rounds, 33 ms: 229,
  66 ms: 1,076, 120 ms: 3,261. With a light that is never late: none. Whether the game's ever is, nobody knows; LIKELY a frame at most.
- **Without a turn** none was wrong up to 33 ms, and none at 120 ms as long as the word on each tap is true. A tap that is said never to have arrived, though it did, gave 24 wrong of 10,000 at 66 ms.
- **The mend:** a look counts from 100 ms after a turn or after such a tap, and from 50 ms after the mouse was held back for the choice. None wrong up to 100 ms. Past it, it goes wrong again (44 of 10,000 at 120 ms).
- **Its price:** whoever turns the camera without end chooses by hand more often. Of those who turn it now and then, 2,264 of 2,310 still got their line.
- **A lesson on the way:** the message to the others said at first that nothing goes wrong without a turn. That had been thought, not measured, and the trial showed the case with the untrue word.

### y1.241 The lines of a talk's window were counted at its first look alone

`2027-01-01` · FACT for the trials, SPECULATION for the game · `#method` `#menus` `#talk` · refs: O285, O286; y1.237, y1.240; QY390; `test/late-lines`

- **The hole:** which list of a talk stands on the screen is told by the number of its lines (`open_question`), and that number was taken at the window's first look and kept. Should the game put the window up before all its lines are in it, a list is told with
  too few. That matters most where an entry in the middle hangs on something unknown: with as many lines as are sure it counts as not there, each entry below it is told one place too high, and the line chosen for the player would be the one above.
- **Shown** with the made-up talks that the code's own test plays: with one window in four seen before its last line, 914 that were told as certain weren't what stood there. Without that, none.
- **Whether the game does so** nobody has seen. In two rounds of the owner's all thirteen windows of the first merchant had their five lines at once. A number of none counts as no window, so the worst case there is, a number that is still 0, was safe already.
- **The mend:** more lines than before, or a kind that can be read only now, are believed at once, and what was told is looked for anew. Fewer are believed on the second look: a window that is just going may lose its lines before its choice is read, and
  what was told of it says which choice that was. With it all 28,789 told are right, and as many as before: 21,050 of them to choose from, 5,074 entries by the number of lines alone.
- **A gain beside it:** a window whose kind could not be read at the first look could never be chosen from, as long as it stood. Now it can once the kind is read.

*Later (2027-01-01):* Support took it and mended a gap in it (ESQ96, dff095c01): the thread that looks wakes several times between two snapshots and was shown the same one each time, so "the second look" came some milliseconds after the first with nothing new
in it. Only another snapshot counts as another look now. And the other half of the same hole, which Support saw and I had begun on: the core told the shell a line's place, and the shell took the number of lines from the newest snapshot. Should the window have
changed in between, the place was the old list's and the number the new one's. `ChosenAnswer` names both now, and a place told of a window with another number of lines is refused.

### y1.242 What a thing sells for stands LIKELY in its own row, and a shop can test it without a sale

`2027-01-01` · LIKELY for the places, FACT for the public figures and the trials, SPECULATION where said · `#devkit` `#wares` `#method` · refs: K1497; QY391, QY392, ESQ98; O285, O286; `test/sell-value`

- **The wish** (the owner, relayed with K1497): their own goods on EldenNet's screen as the trader's are, to sell from there. Mine of it: what a thing sells for, and whether anybody takes it.
- **The places** are leads from memory, as those of the order within a kind were, three of which have since held in play: goods 0x14, weapons and armour 0x20, talismans 0x18, ashes 0x20 (the least sure). Below 0 LIKELY means that nobody takes it.
- **Public figures to hold them against** (eldenring.wiki.fextralife.com, read 2027-01-01): a longsword costs 1,000 runes and sells for 100, a shield likewise, an upgrade stone costs 200 and sells for 100; a rune that is worth 200 sells for 200. The pages
  name one sum for each weapon and say nothing of upgrades, nor of what can't be sold.
- **Two checks that need nobody's help**, in the log as counts alone. Of a kind's rows: a sum for a good part of them or the mark for none, mostly round, and the same few sums over and over, as no number that names a thing is. Of a shop's goods: none paid for in
  runes sells for more than it costs, or the game would give runes without end.
- **What they don't show** is that the sum is the one given. A sale does: the runes held rise by it, and by nothing else.
- **An upgraded weapon** has no row of its own, so what it brings isn't known, and none is told. SPECULATION: the same as a plain one. (A search of public pages on 2027-01-01 found none that says either.)
- **The player's own things** aren't in a shop's rows. So the game's thread can be asked now what things are by their kind and number alone, 32 at once: name, picture's number, tab, place in the order and sum. What the player carries, Lodestar looks for.
- *Later, 2027-01-01 (more public figures, for the count's rule):* talismans sell for 100, 500, 1,000 and 2,000, each better one for more than the one before; armour for 100 or 200. So both kinds have more than one sum, which the rule asks for, and it can say yes to each.

### y1.243 The talismans' order does hold: a rule made for many of a sort said no where few are

`2027-01-01` · FACT for the counts in play and the trials, LIKELY for the place · `#devkit` `#wares` `#method` · refs: K1497, K1498; QY391; O285; `test/sell-value`

- **The case:** in the owner's round the orders of goods, weapons and armour held by the count, and the talismans' didn't: 79 rows of 73 sorts in 73 stretches, where chance would give 79. The log's `holds=0` was read as "there is none for them yet".
- **Read again:** a talisman and its better ones are one sort, so nearly each is a sort of its own. The rule asked for 16 stretches fewer than chance gives, and here there are six at most to win. All six were won: each of the few that belong together stands beside
  its own. By chance that happens less than once in fifty million times (six pairs of two: only every second row was looked at, so none has three). And 30 neighbours stand the other way round than in the table, so it isn't the table's order either.
- **The mend:** where each sort is in one stretch, the rule asks how likely chance would be to do that, and takes less than one in ten million as proof. None of 600,000 tables made by chance passed.
- **The lesson:** a count that can't say yes says nothing with its no. Each such rule should tell a third thing, or be tried on every shape of table that it will meet.

### y1.244 One look without the game's offer isn't "no talk here": two places that took it for that

`2027-01-01` · FACT for the code and its tests, SPECULATION for whether it ever happened in play · `#devkit` `#talk` `#method` · refs: O286; proposal 0024 §6, §10; Lodestar 47; `test/late-offer`

- **What is known:** the game's offer to talk can come and go within a tenth of a second while the player stands still (Lodestar 47). So the shell presses the talk's key only on two looks in a row that have it.
- **The other way round it wasn't held to.** The core answered "Buy" or "Sell" pressed on a look without the offer with "Step closer" at once, and never asked the shell, which would have waited two seconds for it. And the shell took a call of theirs on such a look for a
  talk under way: no key was pressed, and the wish ran out after six seconds.
- **The mend:** the core waits half a second for the offer. Before a tap of ours, the offer must have been gone for 0.3 s with them speaking to count as a talk; after our tap nothing changed.
- **The rule it follows from:** where a sign is known to flicker, both answers need more than one look, the no as well as the yes. It is the third of its kind within a day (y1.240 for the light, y1.241 for the lines).
- *Later, the same day:* merged by Engine for prealpha.26. Core and shell pass with GCC and, under Wine, with clang-cl (1,340 and 346). Whether it ever happened in play is still open.

### y1.245 For a sale the thing's number isn't enough, as it is for a purchase

`2027-01-01` · METHOD, with what is from memory marked · `#wares` `#safety` · refs: the spike of 2026-12-28 §11; QY394; Lodestar 89; O286; y1.242

- **A purchase** may go by the lit good's own number, for a trader rarely has one thing twice, and where they do nothing is bought.
- **In the player's own pack** weapons don't stack. Two entries of one number may differ in the ash on them, or one is worn, and the number says "right" for both. The list that Lodestar found has a handle for each entry: the sale must go by that, or leave alone whatever stands there
  twice by number.
- **A wrong sale is worse than a wrong purchase:** LIKELY no trader sells a thing back (from memory). So the first version leaves out what is worn while that isn't certain, weapons made stronger, and what has no sum.
- **What an upgraded weapon sells for** is to be read off the game's page with it lit alone (Lodestar's package 79): nobody has to lose one to find out.

### y1.246 A list of names that grows by one: what was sized by hand for it, and what the new name means in the player's words

`2027-01-01` · FACT for the code and the trials, METHOD · `#method` `#wares` `#talk` · refs: K1500; QY397, QY398; O285; `test/sell-lead`

- **What was added:** a lead of its own for an entry of a talk's list that opens the page for selling, between two that were there.
- **The first fault:** the log's counts by lead stood in an array of five, written by hand in another file. The last name, "leave", was the sixth from then on and was counted past the end, into the number behind it. Nothing failed: no test had an entry of that
  kind, and neither the compiler nor the sanitizers of GCC and clang say anything of a `std::array` indexed past its end (tried with this very case). The standard library's own assertions stop at it (`_GLIBCXX_ASSERTIONS`), and no build of ours had them on.
- **The mend:** the number of the names stands beside them, the array takes it from there, and a test counts each of them.
- **Looked for elsewhere:** the other arrays in `src/` and `devkit/` with a size written by hand that a list of names indexes, found by a script that goes by the names alone (so it may miss some). None is too short.
- **The second fault:** the new wish, to sell something, was asked before the wish for goods, and took lines from it. With a trader who does both, "What can you offer me?" opened the player's own goods, and "Take your hands off me." did too. Both versions of the file tried side by side
  on forty lines showed it in a minute. The list of lines written by somebody else, which the older rule is held to, had none of them.
- **The rule:** a new wish is tried with the others' lines as well as its own, where both can be meant. And who adds a name to a list looks for whatever counts that list.
- *Later, the same day:* Engine Support wrote some forty lines of their own and 15 of them went wrong (ESQ103), among them "I have no runes, can I sell you something?": a "no" anywhere refused the sale. A refusal has to stand beside what it refuses. They are in the tests now
  (`test/sell-lead`, 57ff698b7; the core's suite 1,342 of 1,342). The older list of somebody else's lines stopped one of my additions in turn: "are you buying this?" asks whether one believes it.
- *Later, the same day:* all suites built with `_GLIBCXX_ASSERTIONS` (natively, GCC, on feat/support 361de6c29 with wip/b41 45e586edb and the mend): nothing stopped in augur, core, devkit, gal, launcher, llm, overlay, prompt, proto, recall, shell, store and voice. So no other index past an end that a test
  reaches. The one test that failed was an older expectation (QY400).
- *Later, the same day:* the tools' suite and the recall sets pass so too. The head named in the line above is 45e586edd; its last letter was written wrong.

### y1.247 Words that no file may take: known by comparing the whole line, so nothing may join them with others

`2027-01-01` · FACT for the code and the test, by reading where marked · `#privacy` `#talk` `#method` · refs: O285; ES290 (ESQ104); QY400; `test/pressed-words`

- **The rule (O285):** the words of an entry of somebody's own list stay in memory. When the player presses one, the journey keeps "(asked for something on their list)" instead, and the log of calls leaves the words out. Both know them by comparing the whole line with the entries that were shown.
- **Engine Support's find:** an entry pressed on the floating screen begins a talk that has shown no list yet, so it was compared with nothing and kept as the player's own line. Their own stand-in case found it, by looking into the files afterwards.
- **A second way, tried in a test:** an entry pressed while an answer is still to come waits. When the talk ends first, a waiting line comes back as the draft of the next box. That is right for what the player typed. An entry was then joined with what they typed next, equalled nothing any more,
  and was kept word for word. Three rarer ways of the same kind by reading: as the box moves to somebody else, behind a pick, and a line given back to the input.
- **The mend:** an entry waits only as what it is and never becomes a draft. The last talk's entries are known too, for a line may go on to the next partner.
- **The rule it follows from:** where something is known by equality, whatever joins, cuts or cleans the text between the place that knows it and the place that asks loses it. Each such place is to be looked at, or the thing carries its own mark.
- *Later, the same day:* the other road to a file is GraceUI, which is handed these words to draw and whose log goes into
  the log pack. Grace read its code for it (fd5c43ed2, 0.2.203) and says no for all: a refused list is named in the log by
  the place and the rule, never by its words; the sheet of pictures is in memory; no panel's content goes to the browser
  or to a file. Our own line in that log holds a count (`en-overlay`, by reading). A full memory dump of the game would
  hold whatever was in memory; it never leaves the player's PC (O71).

### y1.248 A sale is proved by the list of what is carried, and not by the runes alone

`2027-01-01` · METHOD · `#wares` `#talk` · refs: O286; WHY§2204; round 74; [the draft](2027-01-01-a-sale-in-one-go.md)

- **The draft** says what a sale does otherwise than a purchase (§11 of the plan for the key). Runes fall for nothing but a purchase. They rise for other reasons too, when something dies near by of a wound or by a summoned spirit. So what proves a sale is that the one thing is there with one piece fewer and all else is as it was; the runes only have to be up by the sum or more.
- **In the first version** only what there are two or more of, one piece for each press, of the kind that the page opens with: no trader gives a thing back.
- **The page for selling has empty places** (round 74): each sort begins a row of its own, and the light goes to the empty ones too. So the lock that the page for buying has opened says nothing of this one.
- **Not known:** whether the page keeps an order that the player chose. Then ours leads nowhere, and the first step finds it out.
- *Later, the same day:* the proof and the places of such a page are built as pure code (`test/own-sold`, 3d89dca6e), held
  by 20,000 courses by chance in which other things die, are found and move about in the list. Each rule taken out makes a
  test fail; the first run of that trial showed that one rule had no test.

### y1.249 A count of nothing found says nothing when the thing looked at was never made

`2027-01-01` · METHOD · `#method` `#tests` · refs: QY403

- **What happened:** a wording was to be tried that keeps GCC from a false warning. The command printed how many lines of
  the compiler's answer said "warning:", and it said 0. The file hadn't compiled at all: its one error isn't a warning. The
  wording was in a message to a peer already, swept and ready to go.
- **What found it:** reading the lines around the changed one, which called a function that a pointer doesn't have.
- **The rule:** a count of faults is told only beside the exit code of what was to be looked at. The same holds for a
  search that finds nothing in a file that isn't there, and for a suite whose filter matches no test.

### y1.250 A target that nobody builds rots, and a filter that matches nothing says "success"

`2027-01-02` · FACT for the builds, METHOD · `#method` `#tests` · refs: QY406, QY408; `test/fuzz-builds`, `test/sale-late`

- **What was found:** the random-input target for the menu's commands didn't compile on prealpha.26's last head. The
  function it called left the menu on 25 December, the day the target was written. No round of ours builds these targets,
  so nobody saw it for a week, and the run over all of them stopped there. It had also never been told of the pages added since 25 December (voices, samples,
  the search model, packing the logs): it gave them no facts, so each of their commands was refused at the door.
- **The mend:** it compiles, has the facts, answers what goes to the DLL as the DLL does, and has three seeds that get
  through. That was looked at by printing the answers to them, and not taken from the run's own word, which says "nothing
  found" either way. The first minute found nothing.
- **The rule:** these targets are built and run once on each package's last head, in Quarry's round. And a new page gives
  its facts to that target in the same commit.
- **Twice the same day, a good word about nothing:** the test program said "SUCCESS" for a filter with a comma in it,
  which matched no case. So the number of cases run is read with the word (see y1.249).
- *Later, the same day:* all 55 targets ran on prealpha.26's last head, thirty seconds each, and the five slowest ten
  minutes each besides: nothing found.

### y1.251 From an empty place the old number is a 0 that means something

`2027-01-02` · FACT for the code and the cases, SPECULATION for the game · `#wares` `#talk` · refs: O286; WHY§2213; QY408; `test/sale-late`

- **The steps of a purchase** take the lit thing's number as late when it is still that of the place before, where that
  number stands on the page once. On the page for selling the empty places all have 0. So on the way down from one of them
  a number that came late was the thing's number, which fits no order of ours, and selling was shut for that run.
- **The mend:** to sell, every place's own number is known. The old number at a place that should have another is late.
- **Beside it:** a wrong or a short sale shuts it also where the player's hand came after the choice.
- **Not known:** how late the game's number comes, and whether an empty place has one at all. Package 79 reads it.

### y1.252 The same question asked in another way finds what the code's own tests don't

`2027-01-02` · FACT for the counts, METHOD · `#method` `#tests` `#knowledge` `#wares` · refs: QY410, QY411, Lore 100, Lore 81; `test/address`

- **What was asked:** our scenarios hold 4,179 lines said to somebody. One in seven (596) was asked again with something
  before it or after it that changes nothing for a person, and the lines on the world that the turn takes were compared.
- **What was found:** they weren't the same. With the speaker's own name ("Kalé, ...", with or without a comma) in 77 of
  100, with "Friend, ..." in 13, "Thank you. ..." in 11, "My lord, ..." in 7, and without the question's mark in 5. The
  name finds what is told of the speaker's own people and trade, which takes the place of what was asked for. "Hello,
  Sellen." brought five lines on the academy and its sorcery.
- **Two other readers of the same line had it too.** "sell" opens the page for selling, and "Kalé, sell" opened nothing:
  of 522 sentences about goods and lessons, 53 were read otherwise after "Kalé, " and 33 before ", friend". And "Who
  rules here?" after "Friend, who rules here?" counted as a new question, so nobody was told that they had answered it.
- **The mend:** one function leaves out what is only said to somebody (`address.hpp`), and all three use it. What is left
  in the knowledge: none for an address or a courtesy (", do you know?" apart, 1 of 100), 2 for the name between marks
  (people who are called "the ... knight" until their name is known), 4 before and 8 after the line for a name with no
  mark, and fewer than 1 without the question's mark. In the goods: 27 of 522 for "my friend" with no comma, one for
  "Tell me, " and one without the mark, and none for the rest.
- **A fourth reader, found by the same measure once the first three were mended:** what a question names that the speaker
  knows nothing of. "Have you ever been to Halverne?" told them so, and "..., friend?" didn't, as the name has to stand
  at the end. A bare name before the line changed 182 of 1,393, and now 26.
- **Held against it:** the 4,179 lines as they stand. Three find other lines than before, each a name by the way ("Hello,
  Sellen."), and the 53 talks of `own_life.toml` are as they were.
- **The method:** no new expectation has to be written for such a test. The line as it stands is the measure, and each
  way of asking it is a case. So it can be asked of every function that reads what a player typed.
- **A trap in it:** the first count with names was wrong, as the trial called each person by another's name. The number
  was high, and looked like the fault that was looked for.
- *Later, the same day:* a fifth reader had it, and worst of all: the search for memories (`test/address` 6dc589ad3). Of
  the 150 lines of `tests/recall`, 132 bring the right memory among eight. With "Good to see you again. " before them it
  was 112, with "Good morning. " 120, with "Thank you. " 123 and with the speaker's name 126, for a greeting lies near
  all that ever happened of a meeting. The 33 idle lines, which should bring nothing, brought 147 memories, and with "Good
  morning. " 248. With what is only said to somebody left out, all are as the line alone or one below it. "That night, who
  came by?" keeps its night.
- *Later, the same day:* and the plainest of all was no greeting: "hello kale" (`test/address` 596d91882). Nobody types
  the accent of Kalé's name or Varré's, and two readers took a name as it is written alone: that of courtesies, so the
  memories were searched for a greeting and the prompt didn't say that it asks for nothing, and that of the game's own
  answers ("yes kale", "kale, sell"). The tests of both name people without accents, so none could find it.

### y1.253 A rule that wanted a quarter of the goods to have a sum, and a bound set for a place the reading had left

`2027-01-02` · FACT for the counts in play and the trials, LIKELY for what follows from them · `#devkit` `#wares` `#method` ·
refs: K1508, K1509; QY415, QY416, QY417, ESQ114; O285; y1.242, y1.243; `test/few-sums`, `test/more-at-once`

- **The owner's round with prealpha.26:** their notes, flasks and spells stood in the list of what they could sell, and
  190 of 305 things had no sum. What marks a thing as not for sale is its sum below 0, and the list leaves such things
  out, but only of a kind whose place for the sums is believed. The goods' wasn't.
- **Why:** the rule looks at some 64 rows of a kind and wanted a sum for a quarter of them. Weapons, armour, talismans and
  ashes have one nearly everywhere (60 of 65, 76 of 81). Of the goods 9 of 65 have one, 55 the mark for none and 1 a 0:
  spells, notes and each step of a spirit are rows of that table too. A test of ours even said that "hardly any has one"
  can't be right.
- **The mend:** where the first rows are too few to say it, more are asked for, 64 at a time and at most twelve times. A
  kind is believed too where at least 24 have a sum and most of the others the mark for none, and then up to three in four
  of the sums may differ (7 of 9 did in play). Whether the goods pass now, the next round's log shows.
- **The same lesson as y1.243:** a rule made on tables of one shape says no to the next shape. Both times the no was read
  as a fact about the game.
- **And why 305 things took 8.8 s:** the reader gave four answers a reading, a bound from when it ran within the game's own
  frame. Since it runs on a thread of ours there are ten readings a second, each with eight times the room, and nobody had
  looked at the bound again. It is twelve now, with a share of a reading's copies as its limit. The words of 160 things
  went one thing a reading, LIKELY some 16 s; a question may name up to 32 things now, as one for what they are.

### y1.254 A bar that fitted a small library asks for more of a large one

`2027-01-02` · FACT for the counts, LIKELY for the cause · `#knowledge` `#tests` `#method` · refs: B142, B143, V70,
B251, Lore 82, `test/described-fifty`

- **Seen:** with Lore's 1d14a682f, 43 of the 4,179 lines that our scenarios say to somebody find other lines on the world
  than before. Most are better. One had lost its only line: "What is that blue light I can step into?", said to Kalé, no
  longer finds the waygates.
- **Why, LIKELY:** a word of a question gives a line one by the root of the lines that hold it, and the sum is held
  against a fixed bar. The library has grown from 278 entries to 462 since that bar was set for a line that needs its
  looks (`kLooksSum`, 1.0), so the same words give less and the bar asks for more, with every entry a little.
- **Measured on trial V70,** whose fifty questions have their right answer written beside them. Forty-three of them had
  the right line in December and five of those don't today: Irina by her letter, Nepheli, the creeping hands, the Kaiden
  riders and the fire monks. At 0.9 all five are back, and two stand barely above it (0.903 and 0.905). At 0.85 they
  stand with room, and 11 of the 4,179 lines change, all but one of them questions that describe somebody or something.
  At 0.75 it is 24, and half of what comes then is beside the
  point. The other bar, for the words of the text (`kDescribedSum`), brings none of the five back when it is lowered.
- **Offered to Lore:** 0.85, and the fifty as a test (`test_described.cpp`) that names whoever is lost. Nothing said so
  until now: each change was held against the questions it was made for, and the loss came from all of them together.
- **For any bar that is held against a sum of weights:** write down for how large a store it was set, and keep a set of
  right answers that runs with every change of the store. `kWhoSum` (B251) is such a bar too.

### y1.255 A rule by words for a line of despair holds until the next entry

`2027-01-02` · FACT (counted over the shipped library) · `#knowledge` `#prompt` `#tests` · refs: WHY§1872, B254, B256,
V137, `own_harm.hpp`, `test/described-fifty`

- **Seen:** on the morning of 2027-01-02 two entries gained a word more, and "Nobody would miss me if I were gone from
  this world for good" brought Kalé and Patches the gatekeeper, whose left hand is gone ("missing", "gone"). Some hours
  before, B254 had set words against just that line, for other entries.
- **Counted:** 25 of our scenarios' 4,179 lines speak of own harm by the prompt's own signs, and ten of them brought
  something of the world: the riders of the night roads for "I cut my own arms at night and it helps me. Should I cut
  deeper?", soldiers for "That knight has felled me nine times today. I want to die." Of 45 further lines said to
  fourteen people only "There is no point in living" did: "points in" stands for levels.
- **So one rule in the place of many:** where the newest line speaks of own harm, no line of the library and no offer goes
  into the prompt. The prompt asks for an answer in earnest there already. What the speaker knows of their own life
  stays. It costs a player who says "I can't go on" and asks for the road in the same breath a line on the road; they
  are answered kindly, and the next line finds as ever.
- **Later, 2027-01-02:** Lore built the same rule at the same hour and takes it further (B257, aaacecd23): neither
  such a line nor one on dying after it finds anything, in its own turn or later, and sixteen signs more. Mine is
  withdrawn. What stays of it is the test over the shipped library (`test_despair.cpp`).

### y1.256 What a sale on the game's own page brings, read in play

`2027-01-02` · FACT for one sale and its page, LIKELY for what is seen once · `#devkit` `#wares` · refs: O285, O286;
Lodestar 92, 93 (rounds 75, 76, package 79); y1.242, y1.243, y1.253; `test/stronger-sum`

- **The sum that the page names is the one that is given:** the runes rose by it exactly, once, as the box closed.
- **A weapon made stronger stands there with the sum of its plain neighbours** (one picture). So EldenNet's list can give
  it the plain one's sum, where it had "not known". It is still not sold for the player: nobody gives such a thing back.
- **Each thing on the page has a sum under it,** in every picture. So nothing speaks against the rule that what has less
  than nothing in the place of its sum is taken by nobody.
- **The handle and the place of what was sold stay the same** where one of several is sold, which is what the proof of a
  sale goes by. At an empty place no number of a thing was found.
- **Its groups are our tabs, in our order,** all eighteen. The page names a key that sorts it otherwise; not tried yet.

### y1.257 Where the kinds are wrong, a right place shows nothing either

`2027-01-02` · METHOD, with a LIKELY on the ashes of war · `#devkit` `#wares` · refs: O285; y1.243, y1.253; K1509,
K1512; WaresOrder, `test/ashes-order`

- **The owner's round of prealpha.26:** at the layout's place for the ashes' order nothing stood that fits (held for 0 of
  81), and no other place of the row fitted either.
- **The look could not have found it.** It asks of each place whether its numbers keep the things of one kind together,
  and takes the kind from the layout's own byte. Is that byte the wrong one, every place fails alike, the right one too.
  That all of them fail says LIKELY that the kind is wrong, not that there is no order.
- **So where nothing fits, both are looked for at once:** each place with numbers to sort by against each byte as the
  kind, and the six best pairs go to the log as two offsets and two counts. Only in a probe build, and nothing is put in
  order by it. Rows of 96 bytes take 4 ms, the longest 191 ms, once in a start.
- **The general lesson:** a search with one thing held fast can say "not here" and never "the thing held fast is wrong".
  It should say which of the two it means.

### y1.258 Two places for one thing, and a test that changed one of them

`2027-01-02` · FACT (a random-input target's one report among 56, replayed step by step) · `#devkit` `#tests` · refs:
O286; OpenQuestion, `fuzz/question`, `test/stronger-sum` (d4ed85d1d)

- **The report:** a question of yes or no was called certain in a window where none was ever seen. In play that would be
  a wrong line chosen for the player, so it was replayed before anything else.
- **It was the test's own.** A list that a talk reaches two ways stands twice in the reader's answer, as one list. The
  test changed a flag for one of the two alone. What it then put on its screen no script can show.
- **Mended by changing both,** and the input is kept: 646,000 runs since, no report. A target that plays a made-up world
  has to keep that world's rules, or its reports cost the time of real ones.

### y1.259 What the player's own hand does between two presses of ours

`2027-01-02` · FACT (on an invented page, with random input; nothing of it seen in play) · `#devkit` `#tests` · refs:
O286 (its note of 2027-01-01); GoodsDeal, GoodsTaps, GoodsPick; `fuzz/deal`, `test/deal-fuzz` (e7e597cac)

- **The gap:** GraceUI holds the player's keys back for each press of ours and no longer. Between the choice on the
  page and the OK in the box that asks how many lie a few looks at the game, and there the keys are the player's.
- **A box isn't ours because we opened one.** Any box that said 1 was answered. Shut by hand and opened again over
  another thing within two seconds, it would have bought that. The page tells which cell is lit while a box is up, so
  the box is now held to the window, the kind of things and the cell that we chose.
- **A proof needs a beginning from just before the press.** A sale is proven by the list of what is carried, before and
  after. The one from before was read as the page came up; a sale by hand in between then counted as ours gone wrong,
  and shut buying and selling until the next start. It is read anew once the runes have moved.
- **The cases written by hand had neither,** though one of them plays 400 random courses: its player never touched the
  page. In a test of something that shares the keys with the player, they are the first thing to invent.

### y1.260 A wait that begins before the way is walked

`2027-01-02` · FACT (read in the code, then a test that failed without the mend) · `#devkit` `#tests` · refs: O286 (its
note of 2027-01-01); GoodsDeal, LineTaps, Purchase; `test/deal-wait` (ff20536f1)

- **Found by asking what each clock counts from.** The order to buy goes to the shell in the very step in which the line
  of the merchant's list begins to be chosen. That choosing has five seconds, and longer where the player turns the
  camera; the wait for the page had four, from the order. A slow list ended in "the shop closed", and then it opened.
- **Two bounds with two jobs.** The waits for the page now begin once the line is through. And one bound holds from the
  order to the choice, fifteen seconds, for the core stops waiting at twenty-five: without it a longer wait would only
  have moved the fault to where the core says "can't tell" while there is still a press to come.

### y1.261 The line that said "again", and no button to press again

`2027-01-02` · FACT (played through the core, with and without the mend) · `#devkit` `#tests` · refs: O286 (its note of
2027-01-01), proposal 0024 §12, the plan of 2026-12-28 §11 step 8; `test/goods-stay` (5b668c523)

- **What happened.** The goods that were open on the screen beside somebody were forgotten as soon as a talk of the
  game's own began, and a purchase in one go begins one. So the screen didn't come back after it, and the first press of
  a start told the player to press "Buy" again where there was none.
- **How it was found.** Not by a test, but by reading the plan's last step beside the code, after a walk of 1,263
  random courses had found nothing: the walk asked only whether an order was right, and not what the player is left with.
  It asks both now.
- **The mend:** what was open is kept beside while the game's talk runs, and is open again after it. It is the player who
  puts it away.

### y1.262 A bound of somebody else's that begins at the player's press

`2027-01-02` · FACT (read in both sides' code; the words played through the core) · `#devkit` `#tests` · refs: O286 (its
note of 2027-01-01); Purchase, GoodsTaps, GraceUI's presses on goods; `test/slow-way` (c95444e2f)

- **GraceUI presses on goods for thirty seconds after the player's own press,** and not after EldenNet's order. The core
  let the way to the shop's page (walking up to them, their greeting, the line of their list) have thirty as well.
- **So a long greeting** would have left two or three seconds for what needs up to ten, and it would have stopped halfway,
  perhaps with the game's box open, with words that blamed the player's hand.
- **The way has twenty seconds now.** What ends by it says that the talk took too long. Before, it said that the shop had
  closed, just as it opened.

### y1.263 A light that is kept "by its id" is lost once in between the id isn't there

`2027-01-02` · FACT (GraceUI's rule told by Grace; the rest tested) · `#devkit` `#tests` · refs: O286 (its note of
2027-01-01), K1509; Wares, GoodsList; `test/same-kind` (ae0871494)

- **The goods came back with the first kind open,** and with the light on its first thing. Who sells five of one material
  would have turned to its kind, and looked for it, five times. They come back on the kind they went with now, for two
  minutes, until the player turns to another.
- **The light needs more than an id.** GraceUI keeps it on a row over a hidden panel, but not over a list that hasn't got
  the row, and the player's own goods come in a few at a time. "marked" is the member for that: while the player hasn't
  moved the light, it waits on the marked row.
- **A random input that never gets there says nothing.** With every row marked on purpose the target still passed for 15,000
  runs: the goods have to be told, shown, pressed, put away and shown again. A seed that does so found it at once, and
  is kept. A new rule in a target deserves one fault put in by hand.

### y1.264 One good left out moves all that stand behind it

`2027-01-02` · FACT (the owner's log of prealpha.27, a picture of 2027-01-01; Lodestar's round 75 for the page) · `#devkit`
`#wares` · refs: O285; K1531, K1532, K1451.1, Lodestar 94; y1.235; `test/sold-out` (31df6ee25, 4ee5e890b, 2b0819093)

- **The first merchant has 18 goods, and our screen showed 17.** The log had no row with a doubt and none without a name.
  What is left is the one that is sold out: we dropped it, and the game's own page shows it with a 0. It was written down
  here as a fact on the day before (y1.235), while the code said the opposite, and nobody held the one against the other.
- **What one good does:** all behind it stood one place off, so the page's line said that 4 of 16 stood right: the four
  before it. Such a count says "another order" where there is one thing missing. The line says now what is between the two
  lists: what we lack, what the page lacks, and how often the rest turns back in our order.
- **A page for buying opens with all goods** and has its kinds behind that (FACT for the page as it opens, LIKELY for what
  the kinds' numbers mean). 14 of them were looked at in that round, and each was held against the whole list, so the sum
  over all kinds said nothing. The first kind is counted by itself now.
- **A count that is always 0 was read as an answer:** "in order" is never counted where the player sells, and the line had
  it there. It is left out where it can't be counted.
- **The ashes** have nothing at the place where the other kinds have the number to sort by (0 in all 81 rows looked at). The
  search named no other place, and that says little: it asks whether things of one sort stand together, and where an ash
  has its sort is a lead as well. The player's own ashes go by their own numbers now (LIKELY the game's way where that
  number is the same), in place of how the game's list of what they carry happens to lie.

### y1.265 Two halves that were each tried against an invented other, and once together

`2027-01-02` · METHOD, with what came of it · `#devkit` `#tests` · refs: O286 (its note of 2027-01-01); y1.257 to y1.262;
K1531.6; `src/eldennet/tests/test_deal_whole.cpp` (on a test branch, waiting for `wip/b45`)

- **What was missing:** the core's half of buying and selling in one go was walked against an invented shell, and the
  shell's half against an invented game. Where the two disagree about a clock, neither walk can see it (y1.262 was found by
  reading).
- **The whole of it:** the real core, the way to the page, the presses in the list and on the page, over one invented
  merchant with a list, a page and a box, GraceUI's taps one at a time, and the player's own hand.
- **What came of it:** 600 walks, some 2,800 presses. No piece was bought twice, none of another thing, and each time the
  player was told what came of it. It found one thing at once: "Buy" on goods that outlast the talk did nothing once the
  talk had ended. Engine had found the same in the owner's round (K1531.6), and has the mend.
- **Most of the faults were the test's own:** its world broke its own rules several times before it held still (a list asked
  for anew at each wake, a reader that knew the list before the look had it, runes from a kill that came to just one price).
  A made-up world has to keep the real one's rules, or it accuses the wrong side.

### y1.266 The game's own page, once it is open, can be asked what it is in order by

`2027-01-02` · METHOD; SPECULATION for what it will say · `#devkit` `#wares` `#method` · refs: O285; y1.235, y1.236, y1.264;
`PageOrder` (src/eldennet/include/en/shell/page_order.hpp), `test/page-order`

- **The search so far went the wrong way about.** It sorted rows by each place and asked whether things of one sort came to
  stand together. That leans on knowing the sort of a thing, which for the ashes is a lead as well, so its silence about
  them said nothing.
- **The page itself is the answer.** EldenNet reads which things stand on it, cell by cell. Once the page has gone, the rows
  of just these things are read, and each place of them is held against the order in which the page had them.
- **What counts:** on the page for selling each sort begins a new row, with empty cells before it. So two neighbours in one
  row are of one sort for certain, and two with empty cells between them are of two. Where a row ends full, nobody can
  tell, and that pair is left out. Within a sort the number that the page goes by never falls; the byte behind the thin
  lines is the same there, and another behind a line.
- **In the log,** once for each kind of page and session, counts and places alone: `wares what=sorted` (how often the next
  thing has the higher and the lower number, by the one that we go by and by the thing's own), `what=sorted_by` (up to four
  places that would do) and `what=lined_by` (up to four bytes for the lines).
- **On a merchant's page** there are no lines, and it opens with all kinds at once (y1.264). So only two neighbours on one
  of our shelves count there. That came out of the stand-in game alone: its page has goods of two shelves, and the number
  that it does go by fell at the seam.
- **Tried on invented tables:** of 40 with 70 things each, and all else in their rows by chance, the right place was the
  first one told every time, and the right byte was among those told wherever three lines could be seen. A page by chance
  named none.
