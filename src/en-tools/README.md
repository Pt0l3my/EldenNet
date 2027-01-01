# en-tools: eldennet-engine

The command-line host that runs EldenNet's engine outside the game (ARCH §12.3), C++20, MIT. One program,
`eldennet-engine`, with a subcommand each: `render-prompt`, `chat`, `decide`, `speed`, `probe`, `models`, the devkit's
`probe-exe` and `lint`, the spikes' `rec-stats`, `replay` and `spike-report`, Augur's `golden` (this file's subject),
which also checks the prompt goldens, the lint's `lexicon`, and the first conversation's `eval` and `mockllm`.
`eldennet-engine <command> --help` lists a command's options.

## render-prompt --fixture: the dialogue prompt a fixture gives (the first conversation's part A)

```text
eldennet-engine render-prompt --fixture <fixture.prompt.json> [--content <pack>] [--json]
```

Renders the dialogue prompt with en-core's `DialoguePrompt` (src/en-core/src/prompt/README.md) over the pack's
`prompts/` (`--content`, `content/eldenring` by default), from a fixture: an invented persona's record in NPC §3.1's
form with its stage resolved, and optionally the earlier and the current history, the scene, the recap, the reminder,
the tally and block 5b's lines (src/en-tools/lib/prompt_fixture.hpp). It prints the prompt goldens' form: header lines
(the estimate against the 3,520 target and the 4,220 cap, the messages and breakpoints, each block against its cap with
`!` past it, and what the trim took), then the messages in marker form, `[ cache ]` after each breakpoint; or with
`--json` the messages, their parts and marks, the estimate, the blocks and the trim. A refused render prints the
refusal and exits 1: nothing would be sent. The fixtures and their goldens are in `tests/fixtures/prompt/`.

A fixture may name a persona of the pack at a fixture flag state in place of a record and block 5b's lines (`"pack":
{"persona", "flags", "set"}`, S11.3.c): the pack's content is loaded as the core loads it (the index and records, the
world files, the prompts' and lexicon's checks), the flag state (`tests/fixtures/flagstates/<name>.toml`, found from the
fixture's folder upwards, `set` naming aliases set on top) gives the persona's active stage, and its record at that
stage and its grounding (en-core's knowledge.hpp) fill the prompt. The pilot's three fixtures are made so. Since
proposal 0006's step 2 the pack also gives block 7's knowledge lines, chosen as a turn chooses them (`knowledge_lines`
over the fixture's history and recap, the world topic offers among them) and block 3's later truths; a fixture with no
pack may give them itself (`"knowledge"`: a list of `{"certainty", "text", "topic"}`, and `"self"`: a list of
lines; refused beside `"pack"`). The header says `topic lines N` when the trim took N of the talk's lines.

## lexicon: the lint's lexicon (NPC §8.3; O107)

```text
eldennet-engine lexicon fingerprint [--signature] [--toml]
eldennet-engine lexicon check [--content <pack>]
```

`fingerprint` reads words or short phrases (at most three words) from standard input, one a line, and prints the
safety list's fingerprint of each (SHA-256, in hex, of `eldennet.safety.v1:` and the word as the lint normalises it:
content/eldenring/lexicon/README.md), sorted and without repeats, one a line, or with `--toml` as entries of a TOML list.
It writes the words nowhere, not to a file, a log or its own output; a line that normalises to no word or to more than
three is named on standard error by its number alone, and the run exits 1 with the other lines printed. With
`--signature` (v0.4; O161) it prints the fingerprints of the game's own coined words for `lexicon/signature.toml`
instead: one word a line, normalised the same way, under the domain `eldennet.signature.v1:`; a line of more than one
word is refused by its number. `check` reads the pack's `lexicon/banned.toml`, `safety.toml` and `signature.toml` as the
lint and the cards' seed lints do and prints each list's size, or the first problem (its file, line and key, never an
entry) and exits 1.

## probe-exe: the derivation's offline round (R0, O89)

```text
eldennet-engine probe-exe <exe> --derive --leads <leads.toml> --out <derive.json> [--static <label>=<rva>]...
eldennet-engine probe-exe <exe> --sections
```

It reads the game's executable **file**, and nothing else: never a running process and never the game's memory (O73 to
O75); run it with the game closed. It derives what the game access layer needs (en-gal's `derive.hpp`) and writes
`derive.json`, through the numbers-only writer, after the lint has passed it: numbers, fixed words, the leads' labels and
patterns of at most 64 bytes with their wildcards. No path, no name or text read from the file, and no code beyond those
patterns is in it.

- `--leads FILE` says what to look for, by name and shape, never by bytes (ARCH §6.3: what a lead may carry): the
  product name, the FD4 path's suffix, the singletons' names, which singleton's instance the registration takes, the
  task group's name, the task base class, the classes of the vtable sets, and the AOB statics (each a class, or the
  module's base). Labels are its author's own, `[a-z][a-z0-9_]*`; only they reach the report. At most 64 KiB.
- `--out FILE` is replaced if it exists (written beside it as `FILE.part`, then renamed).
- `--static LABEL=RVA` (repeatable; hexadecimal `0x…` or decimal) gives a static's slot that an in-game round found,
  so that a pattern is cut at a reference to it. Without it the static is reported as `needs_slot`, with its class's
  vtable for the in-game search.
- `--help` prints the options, the exit codes and the devkit's disclosure of safe use and of what we condemn (proposal
  0002 §2.4, a draft for the owner to amend).
- `--sections`, alone, is the diagnostic for an executable that is refused: it prints the section table's numbers as
  the table gives them, read with only the checks a safe read needs (en-gal's `read_section_table`), and nothing else:

  ```text
  probe-exe: image size 0x1d000 file size 0x1c00 section alignment 0x1000
  probe-exe: section 0 va 0x1000 vsize 0x8000 raw 0x400 rawsize 0x600 flags 0x60000020
  ```

  `va` is the section's VirtualAddress, `vsize` its VirtualSize, `raw` its PointerToRawData, `rawsize` its SizeOfRawData
  and `flags` its Characteristics, by its index in the table; the image size is SizeOfImage. Numbers and fixed words
  only, as `lint --report` asks of a report: no name, no byte of the file. Exit codes 0 (printed), 2 (usage: with any
  other option) and 3 (the headers or the table cannot be read).

**The game's leads** are `gal/leads.toml`: only what the design names, each with its section (ARCH §6.1 to §6.3).
The design names no task base class, so its `[task] base` holds a marker of ours that matches nothing, and R0 reports
the task `missing`; GameMan and FieldArea are left out until a design document gives their classes.
**The R0 package** for the owner, `EldenNet-devkit-R0.zip`, holds `eldennet-engine.exe` from the clang-cl Release
build, `gal/leads.toml`, `README-R0.txt` (what the tool reads, writes and never does, and the disclosure above),
`LICENSE.txt`, `THIRD_PARTY.md`, `THIRD-PARTY-NOTICES.txt` (the three libraries' licences) and `SHA256SUMS`, which
DataPiler 0.2.41's `probe_exe` step checks the tool and the leads file against before it runs them.
`EldenNet-devkit-R0b.zip` is the same package with the reader that keeps only the loader's rules on sections, and
`--sections` (README-R0.txt says how to run it); derive.json's format is unchanged. `EldenNet-devkit-R0c.zip`, for the
second offline run, carries the kit R0's review asked for (the FD4 finder's path search and its decoding of each hit,
an idiom's 65,536 hits, tables of wider entries, the product name without symbols, and the diagnostics below) in the
same folder, `EldenNet-devkit-R0`, with the same command lines, so DataPiler 0.2.41's job runs it unchanged.

**For DataPiler's job (roadmap S7.11.h).** Exit codes:

| Code | Meaning | derive.json |
|---|---|---|
| 0 | Everything the round derives offline was derived (`"complete": true`) | written |
| 1 | Something was not derived: each item's `status` says what (`missing`, `ambiguous`, `refused`, `not_unique`, `depends`) | written |
| 2 | A usage error (an unknown option, a missing `--derive`, `--leads` or `--out`, a `--static` that names no static of the leads or is no RVA) | not written |
| 3 | The executable cannot be read, is larger than 1 GiB, or is not a PE32+ image for x64 | not written |
| 4 | The leads file cannot be read, is larger than 64 KiB, or was refused (each problem on a line: `leads: <where>: <problem>`) | not written |
| 5 | The report was refused by its own writer or by the lint: a defect of ours, to report | not written |
| 6 | derive.json cannot be written | not written |

Messages go to standard error, one line each, starting `probe-exe: `; none shows a path or anything read from the
executable (a malformed image's message gives the problem and an offset; a leads file's, the key where it lies). A
section the reader refuses is named by the rule it breaks, its index and its numbers, in `--sections`' words, in a line
of at most 251 characters with no path sign, so that DataPiler's log shows it whole:
`probe-exe: the executable is not a PE32+ image for x64: a section is misplaced: section 1 starts below the end of
section 0, 0x9000; va 0x1000 vsize 0x8000 raw 0xa00 rawsize 0x600 flags 0x40000040 (at 0x1b0)`. The rules are the
loader's own (en-gal's README): virtual ranges aligned, ascending, disjoint and within SizeOfImage as the loader rounds
it, and no raw range that wraps; raw ranges in any order, overlapping, shared, empty or past the end of the file are
read as the loader maps them. On success one summary line goes to standard output:
`probe-exe: derive.json written (complete|incomplete): fd4 <status>, <n> of <m> singletons; registration <status>;
task <status>; group <status>`. It holds the file and a copy of its sections in memory (about twice the file's size),
and decodes `.text` a few times over: here about 3.5 million instructions a second, a third of a second for 3.5 MB of
code; with `--static`, each static adds up to 16 passes over `.text`.

**derive.json** (`"report": "derive"`, `"schema": 1`): `complete`; `image` (the fingerprint: file size, image base,
TimeDateStamp, SizeOfImage, FileVersion and ProductVersion, `region` ww, jp or other, `product_name` matches (once
symbols are removed), differs, absent or not_given, the translation, the section table with the usual names or `other`);
`fd4` (the path strings and their references, the idiom's pattern, captures and hits, part 2's scan's verdict on it, the
name layout, the hits accepted and refused by reason, and each singleton by label with its static, class object, getter
and sites); `rtti` (the locators and vtables found, each vtable set's primary and subobject vtables, the task classes'
vtables, slots and run slot); `register` (the candidates, best first, each with its callee, call sites, argument
registers and whether they agree, and the first one's pattern); `group` (the index candidates and where they came from);
`statics` (each static's class vtable, slot, references and pattern); `confirm` (what an in-game round must confirm,
as fixed items with a label or a number); `stats` (instructions decoded, bytes that did not decode, base relocations).
Every pattern carries its length, fixed bytes, where it hit, its function's entry and length, its anchor (at least 5),
its matches in `.text` (1) and whether part 2's scan resolved it.

**What R0c changed in derive.json, within schema 1.** DataPiler 0.2.41's guard checks a report against its own copy of
schema 1's vocabulary, every key and every word: a new key, or a new word such as `matches_without_symbols`, would make
it refuse the whole report. So R0c adds no key and no word. `product_name` is `matches` when the names agree once
symbols are removed (the gate compares so too), and every diagnostic below uses schema 1's keys, nested where they say
what they count. A new key waits for a schema 2 and a DataPiler that reads it.

| Where | What it holds |
|---|---|
| `image.names` | `of`: the characters of the version resource's ProductName; `agree`: those left once symbols are removed. Fewer means it matched without them |
| `fd4.refused` | R0c's finder, by reason: `unreadable` now also counts a hit that does not decode as the idiom (its static, class object or path not a RIP-relative operand, its getter no relative call) |
| `group` | `references`: instructions addressing the name; `matches`: 8-aligned pointers to it. Each candidate: `length` the stride of its entries (8 for plain pointers), `entries`, `index` (its place), `offset` how far before the name pointer code addresses the entry (its start; 0 where code addresses the name field itself), `encoding`, `value` the index field its entries hold, if one holds its place plus a constant. Tables of two entries or more come first, then code, then lone pointers (`entries` 1), which give no index |
| `statics[].matches` | Type descriptors of a class or struct of the class's own name, in any namespace (0: no RTTI by that name anywhere) |
| `stats.sections` | Every executable section, decoded through as `.text` is: `section`, `rva`, `virtual_size`, `instructions`, `undecodable` (bytes stepped over), `entries` (runs of them), `hits` (runs right after an instruction that does not fall through: data after code), `matches` (runs whose first byte is a VEX, EVEX or XOP escape: C4, C5, 62, 8F), `functions` (undecodable bytes inside functions of the exception directory), `path_references` (instructions addressing an FD4 path string) |
| `stats.fd4.candidates` | Per reference to a path, what the site search found, as `index` and `references` (the count): 0 a site; 1 decoding from the function's entry does not land on the reference; 2 a head whose jump does not pass it; 3 no head but a compare of a RIP-relative quadword with zero before it; 4 no head but a 64-bit load of a `.data` static before it; 5 none of these within 24 instructions before it |
| `stats.fd4.sets` | The head shapes, largest first (8 at most): `index` (rank), `sites`, `sites_matched` (of them, matched by the idiom) |
| `stats.fd4.captures` | Where the idiom's sites load their paths, as their references show (16 largest buckets): `capture` path, `at` (the displacement's offset from the site's start) and `insn_end`, `length`, `index` (references into `.rdata` between the jump and it), `slot` (the register it writes, 0 rax to 15 r15), `value` (its opcode: map × 256 + byte; 141 lea, 139 mov from memory, 184 to 191 mov of a 64-bit immediate), `sites` (the count) |
| `stats.fd4.idiom` | `hits`: the idiom's; `captures`: where R0c's finder found each accepted hit's path, as above but `hits` for the count, and `anchor` (bytes before the hit) for a load hoisted before the head instead of `at` and `insn_end` |
| `stats.fd4.accepted`, `stats.fd4.refused` | R0's rule over the same hits, for the comparison: no decoding, and the first reference into `.rdata` after the pattern taken for the path |
| `stats.fd4.names` | Of the accepted hits' class objects: `of` how many, `agree` how many the best name layout reads (with its `offset` and `encoding`, even under half), `fixups` how many have a base relocation in their first 128 bytes (a pointer the file initialises), `unreadable` how many lie past the raw data the file holds of their section (zeros until the game writes them) |
| `stats.fd4.classes`, `loads`, `calls` | Distinct class objects, statics and getters of the accepted hits |

## lodestar find

```
eldennet-engine lodestar find <exe> --gal <folder> --out <report.json>
```

The first of Lodestar's devkit commands (proposal 0005 §9.7; `check` is still to come). It reads a game's
executable file, never a running game (O73, O75), with what gal/ says to look for (`leads.toml` and `recipes.toml`,
both required; `builds.toml` for the gate's verdict; `ids.toml` for the labels of `lead_classes`), and writes a
report of kind
`lodestar`, schema 2, which passes the lint before it is written. The report's places:

| Key | Holds |
|---|---|
| `complete` | The accessor has a recipe, its count within `expect_matches`, an accepted site, one class object for each static and one static for each class object, and no site that the shape alone accepts. Sites the withdrawn pattern alone accepts do not count against it: they are reported with why the shape leaves them out |
| `image` | `file_version`, `time_date_stamp`, `size_of_image`, `file_size`, the counts of `sections` and `functions`, and `build`: `known`, or the gate's reason (`no_version`, `unknown_build`, `fingerprint_differs`) |
| `accessor` | `recipe` (recipes.toml holds one); `hits` (places the shape stands at), `sites` (kept), `accepted`, `refused` (by `reason`, with its `count`), `expect` (`within`, `below`, `above`); `statics_found`, `class_objects`; `shared_class_objects` and `shared_statics` (class objects that go with more than one static, and the reverse: 0 when each manager has one slot and one class object of its own); `statics`, each a manager's slot not yet named: its `rva`, its `class_object`, its `sites` and up to 8 `witnesses` (the loads themselves); `getters` |
| `accessor.pattern` | The comparison with the withdrawn pattern, cut again in memory and never written: `cut`, its `hits` and `accepted`, the accepted sites in `both`, `only_shape` and `only_pattern`, and the distinct statics its accepted sites load (`statics_found`). For the sites the pattern alone accepts: `why`, by the shape's `step` that differs (0 is the first) and how (`differs`: `narrow`, the form in all but its width, a load or a test that is not 64-bit; `other_register`, a 64-bit test of another register than the one loaded; `other`; `undecodable`), each with its `count`; and `only_pattern_statics`, the statics that only those sites load, each with its `rva`, `class_object`, `sites` and those sites as `witnesses` |
| `classes` | For each class the leads name: its `label`, `status`, `type_descriptor`, `classes_derived`, and its `vtables` (primary, ascending, at most 64) |
| `lead_classes` | For each manager the leads ask for, under the catalogue's label (`id` 0 and the lead's own label where the catalogue does not hold it), what the image holds under the lead's name, in counts: `named` (classes with tables of methods whose innermost name is the lead's), `named_imp` (the lead's with Imp), `vtable_count` (the primary tables of methods of those classes and of every class deriving from them) and `texts` (the places where a type's name of either form stands at all, in any namespace). No name is written. A lead with zeros everywhere has no class to be named by |
| `table` | The task groups' table: `status`, `rva`, `entries`, `stride`, `has_name_offset` and `name_offset`, `wide`, and the lead's group's `index` |

Every value is a whole number, a boolean, a fixed word or one of the leads' labels. The vocabulary has no key that can
hold bytes, a pattern, text, a name or an instruction in any form, so `lint --report` refuses a report that carries
one. Exit codes: 0 written and complete; 1 written, something to read first; 2 usage; 3 the executable refused; 4 a
file of gal/ refused; 5 the report refused (a defect); 6 the output not written. No message repeats a path. CTest's
`en_tools_cli` runs it on the derivation tests' invented program.

## lodestar diff and lodestar carry

```text
eldennet-engine lodestar diff <old table> <new table> [--same-build]
eldennet-engine lodestar carry <old layout> <draft table> --build <key> --out <layout>
```

The day the game is patched, on our own numbers alone (`table_diff.hpp`; the day's steps are in the documents'
`docs/ops/patch-drill.md`). A table is a file of gal/layouts, or the draft that a read round writes
(`lodestar-table.toml`), whose places alone are compared.

`diff` says, a line each, what moved (a list of methods as one move, with its least and greatest distance), what changed
in value, what is lost, what is new, and what was found with fewer witnesses. A value that is only a lead in the new
table is unread, not the same, and the last line says how many are still to be read. A place that moved is no difference
between two builds; with `--same-build`, for a draft of the build the old table is for, it is one. Exit codes: 0 every
place found and every confirmed value the same; 1 something to read; 2 usage; 4 a table refused.

`carry` writes the layout a new build begins with: the places from its draft, and all else from the old build's layout as
leads, the items' lists of names among them. It leaves out the old build's `probe_record`: until the new build's own is
written there, the layout is refused. Its head names the tables that have no status of their own. Exit codes: 0 written; 2 usage; 4 a table refused; 6 not written.

## lint --report, lint --recording and lint --gal

```text
eldennet-engine lint --report <file>
eldennet-engine lint --recording <file>
eldennet-engine lint --gal <folder>
```

The check every numbers-only report passes before it leaves the PC or is committed (plan §1.2; DataPiler's guard checks
the same, DP36). `--report` reads the file's `report` key and checks the file against that kind's vocabulary
(`derive`, or `lodestar`, the finder's and the read-only round's; both vocabularies are en-gal's; or the spikes' own,
below):
every key known and given once, every value of its key's type, strings only as the key's fixed words, labels or
canonical patterns of at most 64 bytes, no float, no null, at most 64 patterns, nested at most 16 deep, at most 256 KiB.
So a path, a free string, a name and a byte run longer than a pattern are refused. Exit codes: 0 clean (`lint: the
report is clean`); 1 refused, each problem on a line of standard output, `lint: <where>: <problem>`, never quoting what
was there; 2 a usage error, or a file that cannot be read or is larger than 256 KiB.

`--recording` checks eldennet.dll's recording (`*.ensnap.jsonl`, src/eldennet/README.md) the same way, line by line:
every line one report of the kind `recording`, whose keys may also hold a finite number that is not whole (a
position, a distance), each problem with its line (`lint: line 12: chars[0].pos: ...`). Exit codes as above, a file
larger than 512 MiB being 2 (`lint: the recording is clean`, `... is refused`).

`--gal` checks a gal/ folder before it is committed or packaged (ARCH §6.3): `builds.toml` (required), `ids.toml`,
`patterns.toml` and `leads.toml` (each if present) read as the DLL and probe-exe read them, and each build's layout with
`load_layout`'s checks in a dev build's mode (leads allowed; what the read groups need is the DLL's to check at boot).
`ids.toml` is Lodestar's catalogue (proposal 0005 §4; en-gal's `ids.hpp`): a layout that holds a table's items
(schema 2) is checked against it, and refused when the folder has none. `recipes.toml` (if present) is read as the DLL
reads it (en-gal's `recipes.hpp`); every recipe needs its derivation note and may list only builds builds.toml holds.
The clean line ends with the catalogue's and the recipes' counts (`ids 20, recipes 1`).
Every pattern needs its derivation note, `derivations/<id>.md` (ARCH §6.3, DESIGN O27), and every build a pattern
lists as confirmed must be one builds.toml holds. Each problem is printed as `lint: <file>: <where>: <problem>`, never
with a value; on success one line, `lint: gal/ is clean: builds 1, layouts 1, patterns 1 (confirmed in no build: 1),
leads.toml read`. Exit codes as above, 2 for a folder without a readable builds.toml. ARCH §6.3's check that no
pattern holds a byte string quoted in `docs/research/` needs the design branch's research folder beside it, and waits.

## foes-sheet (probe builds only)

```
eldennet-engine foes-sheet [--job <the job's id>] [--folder <the folder of lodestar-found.json>]
```

The contact sheet of a run of the foes watch (plan 19, and every focused job): one static page, `foes-sheet.html`, written beside the
round's report, that lays each picture of the game's window beside the report's row of the moment it was taken
for. It reads the report, which must pass `lint --report` first, and the names of the files in the `shots` folder
beside it; it opens no picture. The page holds numbers and our own labels only (every number written anew, every
label one of our own list), has no script and no outside resource, and links only to a file whose name passes the
pictures' own rule (`en::proto::watch::shot_parts`); other names are counted and left out. The page of an earlier
run is removed first, so a run that gives none leaves none behind. Without `--folder` (Windows) it finds the
read-only round's folder as the launcher does. `--job` names the folder of a focused job's last run in it. Exit 0 with the page written, 1 with none, 2 for a wrong call.

The command and its page writer (`probe/`) are compiled into the tool only where `EN_PROBE` is on, as the
launcher's capture is; `tools_foes_sheet_check` holds every built tool to that by its bytes. The page stays on the
tester's PC.

## rec-stats, replay and spike-report (the first in-game build's part 9)

```text
eldennet-engine rec-stats <recording> [--out FILE]
eldennet-engine replay <recording> [--out FILE] [--events FILE]
eldennet-engine spike-report s0a|s0b|s0c|s0d [--spikes DIR] [--recordings DIR] [--log FILE]... [--recording FILE]...
                             [--run FILE]... [--need N] [--session-s S] [--out FILE]
```

Each reads what the owner's PC wrote, numbers and fixed words only: eldennet.dll's recordings (`*.ensnap.jsonl`, linted
first as `lint --recording` lints them, then read back with en_shell's `read_recorded_line`, the recorder's own words)
and the launcher's spike logs (`%APPDATA%\EldenNet\spikes\<spike>-<stamp>.jsonl`: a line per run with its load
`mode`, then the tally), and, for spike-report, eldennet.dll's reports of S0 runs (`spike_run`, schema 1, which
`lint --report` knows too). Each writes a numbers-only report through en-gal's writer, of the kinds `rec_stats`,
`replay` (schema 1) and `spike` (schema 2 since 2026-11-23; `lint --report` checks them), to `--out` or, for rec-stats
and replay, to standard output.
`docs/design/spikes/formats.md` describes the inputs and the reports for DataPiler's importer.

- **rec-stats**: the lines by kind; the header (game version, region, EldenNet's version, the spike, a probe build,
  the files); the length; the snapshots (count, `gap` flags, intervals over 1 s and over 5 s, the longest, the rate in
  mHz, the most characters, the flag frames); the task (the snapshots' build times at p50, p99 and the most, and the
  C13 histogram's p99, last and highest); each group's faults (summed: a snapshot holds its own tick's), whether it
  tripped and in how many snapshots it was Ok; the lifecycle messages; the core's changes by kind; the gate's openings,
  closings and time open; the banners; the commands; the Marks.
- **replay**: the recording's inputs (its lifecycle messages, banners and snapshots, in their order, each at the
  latest time seen so far) stepped through en-core's v0.1 slice, and so Augur (part 11), again, and its changes (what, from and to) compared
  with the changes the recording holds, which the DLL's core answered in game: `agree`, or the first that differs.
  The name of a playthrough was never recorded, only its length, so a stand-in of that length takes its place (the
  core tells playthroughs apart by slot, class and name together). Exit 1 when it disagrees: the core or the recorder
  has a defect, or the file was changed. The report adds Augur's events: `events` (their count) and `event_kinds`
  (each kind's count), and `--events FILE` writes them in the golden files' form, so that a recording can become a
  route (below).
- **spike-report**: DESIGN §16.1's pass rules on the table-based start (since 2026-11-23; report schema 2), each `pass`,
  `fail` or `not_measured`, with its value and limit. Its inputs: the launcher's logs, eldennet.dll's reports of the
  runs (`eldennet-spike.json`, kind `spike_run`, linted first; `--run`), the spikes folder whole (`--spikes`: its
  `*.jsonl` logs and each run's folder `<word>-<n>` with its report) and the recordings folder (`--recordings`: each
  recording joined to a run of the spike by the game's process id in its name, and its header's spike; with no run's
  report, every recording of the spike). A spike whose start stopped short of its reading says what it waits for
  (`waits`: layout, files, build, anticheat, not_started), in the report and in a plain line on standard output, and
  what needs the reading is not measured, never failed. `--session-s` stands in for S0-B's two hours in the tests.
  - `s0a` over `--log` files: per load mode (`suspended`, early; `window` or `title`, late), `runs_per_mode` (at least
    `--need`, 20 by default), `ready_or_l1` (every run Ready or L1: a banner or inert) and `no_crash`; and
    `both_modes`, not measured until both loads have run. Over the runs' reports: `table_checked` (every run's table
    held ids and refused none; a run with no report counts against it), `table_unchanged` (and checked again once the
    start stopped, none refused or moved: the image untouched where the table points) and `no_call` (no call into the
    game); not measured with no report, or no table. Per mode too: the items resolved (least and most, of how
    many), the runs by discovery pass (the retries at +5, +15, +30 s) and the time to Ready (p50, most). The
    third-party rows (O91) are the owner's runs under the same rules, a log each.
  - `s0b` over the session's recording, its report and its log: `ready_start` (the start reached its reading; not
    measured when it waits), `session_length` (at least 7,200 s of snapshots, or of the reader's own time without a
    recording), `faults` (0 confirmed), `no_trip` (no group the reading started with tripped: a group never on is no
    trip), `task_p99_us` (the C13 p99 at the session's end, at most 500), `no_crash`; and the reader's steady counts
    (`steady`: torn, held, unconfirmed) and `reading_ms`.
  - `s0c` over each session's recording and the s0c log: `gate_closed_unless_solo` (no snapshot of another world, a
    lobby, another player or anti-cheat left with the gate open: the core closes it on the first, so its change
    follows that snapshot's line; not measured when the start waits and no snapshot was made), `connections` (the game's connections beyond this PC, at most 0), `no_crash`, and
    `online_menu`, the owner's to see (never measured); the gate's openings, closings and time open.
  - `s0d` over the session's recording, its report, its log and the s0d-crash log: `faults_caught` (at least `--need`
    faults caught, 20 by default: the start's trial and the recording's injected faults; `trial` {`forced`,
    `caught`}), `breaker_tripped` (a group's breaker tripped; not measured when the start waits, or no group was given
    the faults), `no_crash` (the session), and `crashes_recorded` (every forced crash recorded by the watcher).

  The verdict is `pass` when every rule measured passes and none is missing, `incomplete` when one could not be
  measured from the files given (`online_menu` aside), else `fail`; each rule is a line on standard output
  (`spike-report: rule=task_p99_us status=pass value=310 limit=500`), then the verdict.

Exit codes: 0 written (replay agreeing; spike-report passing); 1 replay disagreeing, or a spike's verdict `fail` or
`incomplete`; 2 a usage error, or a file that cannot be read, is too large (a recording 512 MiB, a log 16 MiB) or is
refused (a recording by the lint, a log line that is not the launcher's); 5 a report refused by its own writer (a
defect of ours). No message quotes what a file held.

## golden: Augur's golden files (part 11) and the prompt goldens

```text
eldennet-engine golden [check|update] <route.scn | recording.ensnap.jsonl | fixture.prompt.json>
                       [--golden FILE] [--changes FILE] [--content DIR]
```

A prompt fixture (`tests/fixtures/prompt/<name>.prompt.json`) is rendered as `render-prompt --fixture` renders it, over
the pack `--content` names (else the nearest `content/eldenring` above the fixture), twice, each time with the
templates loaded afresh: the two must agree byte for byte (MEM §12.11's T5), or the check fails. Its golden file is
`golden/<name>.prompt.txt` beside the fixture, with its own `CHANGES.md` beside it, checked and updated as a route's is.
A fixture's block 2 past its 120 tokens fails the check and is never written (WHY§388: test content, like shipped
content, is held to block 2's cap; the content's load refuses such a record).

Runs a scenario or a recording through en-core and Augur, checks a scenario's expectations, and compares the events,
in the golden files' form (src/en-augur/README.md), with the route's golden file: `tests/golden/<route>.events.jsonl`
beside the input's folder, or `--golden`. The comparison is exact, times included: replays are deterministic (C12).
`check`, the default, prints our own diff on a difference (`@@ golden line N, run line N @@`, then `-` the golden's
lines and `+` the run's, with a line of context, at most 40); then it checks that `CHANGES.md` beside the golden file
(or `--changes`) has a line naming `` `<route>` `` and the golden file's hash, so a golden file that changes without its
entry fails (ARCH §8.12). `update` (or `--update`) rewrites the file (beside it as `.part`, then renamed), prints the
diff and the line CHANGES.md needs; it writes nothing when an expectation fails. A recording's route is its file name
without `.ensnap.jsonl`.

Exit codes: 0 agrees (check) or written (update); 1 differs, an expectation failed, or CHANGES.md lacks the entry;
2 a usage error, an input that cannot be read or parsed (a recording refused by the lint), or a file that cannot be
written. No message quotes an input beyond a word of the DSL's own grammar.

**The scenario DSL** (`tests/scenarios/*.scn`, `lib/scn.hpp`): ARCH §8.12's synthetic DSL in our own form for what v0.1
can say. `route <name>`, `seed <n>`, `step <ms>` (the snapshot period, 250 by default), `end <ms>` (3 s after the last
action by default), then `at <ms> <verb> ...`, applied at the first snapshot at or after its time, in the file's order:

| Verb | What it does |
|---|---|
| `spawn <name> team=<n> pos=x,y,z [hp=c/m] [param=<n>] [offscreen]` | a character (handles are invented, from 0x1000); `spawn player hp=.. pos=..` sets the Tarnished's |
| `despawn <name> [bar=stays]`, `move <who> to=x,y,z [over=<ms>]` | gone, with its boss bar still up if it stays; moved, in a straight line over the time |
| `hit <a> -> <b> dmg=<n>`, `heal <who> amount=<n>`, `kill <who> [by=<a>]` | HP down with `last_hit_by` set; up; 0 with the dead bit (the Tarnished's death count + 1) |
| `lock <name>`, `unlock`, `throw <who> <n>` | the Tarnished's lock-on; a throw state |
| `ride on\|off`, `place <id>\|none`, `banner <n>\|none`, `talk on\|off`, `ng <n>` | the ride, the place, the banner, a popup's talk id, the journey |
| `boss <name> on\|off [bar=<name id>]` | a boss bar for the character (its name id, by default its `param`) |
| `session solo\|coop`, `title`, `load [over=<ms>] [revive]` | another player in the world (the gate closes); the title screen; a loading screen, the Tarnished revived after it |
| `wait`, `drop_snapshots <n>` | nothing; the next n snapshots are not delivered (gaps) |
| `set_flag <alias> on\|off` (the core mode's, with `flags on`) | a flag of the catalogue, set or clear from then on |
| `call <words>` (the core mode's) | the talk key and, if it opens a call-out's box, the words (NPC §9.7) |

`say` (the Pipeline source) is refused with the version it waits for; `expect bark` points to `expect line` (the core mode's, below). Expectations: `expect event <Kind> [field=value ...]
[within <a>..<b>]` (at least one), `expect no <Kind> ...` (none), `expect count <n> <Kind> ...` (exactly n) and `expect
audience <Kind> ... = [<ids>]` (the first match's audience). A field is a top-level key of the event's golden form
(`subject`, `object`, `key`, `class`, `conf`, `count`, `merged`, `source`) or one of its payload's; a character matches
by the scenario's name, a list as `[a,b]`, a number within 1e-6. The player plays the lifecycle messages a session
starts with (DataReady, then the playthrough's), and a snapshot every step: a solo world of one's own, every group Ok,
the Tarnished at the given place, its play time rising.

## lint --knowledge, golden --unlock and golden --book: the knowledge files (proposals 0006 §9.3, §9.4 and 0015)

```
eldennet-engine lint --knowledge <content folder> --states DIR [--release] [--light-open FILE] [layers]
eldennet-engine golden [check|update] --unlock <content folder> --states DIR --golden FILE [--npc ID]...
                                         [--per-npc] [layers]
eldennet-engine golden [check|update] --book <content folder> --states DIR --golden FILE [layers]
```

Each loads the content folder as the engine does (the lore library under `knowledge/lore/`, one file per NPC under
`knowledge/npcs/`), build its knowledge and read every fixture flag state in `--states` (`*.toml`, by name). The
layers are for test content, each given as often as needed: `--overrides DIR` lays a folder over the content as the
player's overrides are, `--bind ID=FILE` adds a test-only persona (its row in the index, its file as
`personas/ID.toml`), and `--characters FILE` names profiles with no stage track (`[[character]]` tables of `id`, `at`
and `home`) until the content has its index of characters.

- **lint --knowledge** prints the content's own errors, then each finding of en-core's `lint_units` as `KN4 warn
  <file>:<line>: <key>: <fixed words>` (KN1 to KN18; errors, warnings and reports), then a line of counts. No
  finding prints a value of a file. `--release` adds KN6's reports and KN10's errors: a library entry, an NPC's
  knowledge file or a profile whose `review` is empty or `pending`, or a card whose lines the owner has not read
  (`reviewed`, O166), is refused for a release (PL12), so text nobody has reviewed never ships. `tools/release` asks
  this before it makes a player's package. It also names, in two PL10 reports, every profile no verified row,
  placement or bar of the game reaches, and every great foe of the journey whose bar we do not know. KN8 allows the words of `lexicon/public.toml` beside a text's own
  lexicon. Every rule reads a memory term in the unit's favour (proposal 0008 §3 rule 2), so KN5 takes a chain of
  memory terms alone for no criterion. KN15 is the encyclopedia's (`encyclopedia/`, proposal 0015): every entry of the
  shipped library stands in one record, a link has its way back, `opens` says what the texts do, a region has a name
  for the page, a profile has a public summary, and a locked text has a place or an event that can open it. KN17 holds
  a library entry's `called` to the text it is the name in, and whoever a profile calls by a name (`calls`) to the
  characters of the indexes. KN18 warns of a library text that no character is given at any of the states. With
  `--light-open FILE` KN22 warns of a key of the light check that its own character may say from the start of a journey
  (the state `fresh`), by the key's short id and the line it stands in: the thing it guards has become common knowledge,
  or the word means something else there. FILE names those that stand there on purpose (the shipped content's is
  `tests/knowledge/light_open.toml`), and one of them that no longer does is told too. Exit codes: 0 no error (warnings
  and reports are printed), 1 an error, 2 usage or an input that cannot be read.
- **golden --unlock** compares the unlock golden (per NPC with a knowledge file and state: each open unit's block,
  mode, certainty, effective spoiler, version and id, with its text below it, folded at 120 columns) with `--golden`,
  or rewrites it (`update`). `--npc ID` keeps it to the NPCs named, so a test content's golden does not move with
  the shipped content it is laid over. The shipped content's own is `tests/knowledge/golden/unlock.txt`. A
  difference is printed as the lines one side lacks, under their NPC, state and unit. The golden has two forms, and
  the command is the same for both. One file holds every NPC's sections (the fixtures'). Or, so that no one file
  grows with the roster, `--golden` names an index of `@ unlock/<npc>.txt` lines and each NPC's sections stand in
  a file of its own in the folder beside it that bears the index's name (the shipped content's); `update --per-npc`
  writes this form, and an update keeps the form it finds. Then a check compares the index first (a file no NPC
  has, an NPC with no file), then each file; an update removes a file the old index names and the new one does
  not, and touches nothing else in the folder. Each state lists a stranger's
  reading first; a line that starts with `~` is a unit only what the NPC remembers of the Tarnished opens (a memory
  term of proposal 0008: `met`, `attacked`, `beside`, `saw_fall`), shown as it stands with every such term read in
  its favour, so a reviewer sees the most familiarity can add at each state.
  Exit codes: 0 it agrees or was written, 1 it differs, 2 usage or an input that cannot be read.
- **golden --book** compares the encyclopedia's golden (`tests/knowledge/golden/book.txt`): how many records and locked
  texts are open at each fixture state, then every locked text with what opens it, a place or an event, and the states
  at which it is open. A text that is not listed is open from the start, so a new line there is a text locked, and a
  line gone is one that players will read from the first day. `tools/encyclopedia/check.py` works out the same counts
  from the files alone, without the engine. Exit codes as above.

**explain --inside** lists, for the review, every tie from inside of a `[belongs]` (Lore's e175): each unit it opens,
under the character, the tie's key and its criteria as written, with the text written for one who is of the thing
that the character is given in the outside account's place, or "given as it stands" where the unit has none; a part
another tie gives is listed only under that tie, and one the tie holds back that no path gives is "held back, never
given" (Lore's e185); then a line of counts. A tie from
inside both holds its units back on every other path and gives that text, so each is read as a sentence said to that
character; two once told a character it was what it was not. `--npc ID` keeps it to those NPCs. Unlike the lint, it
prints the texts.

```
eldennet-engine explain --knowledge <content folder> --inside [--npc ID]... [layers]
```

The lint also reports what the build accepted and says so (KN1): a tie to the track of a persona the player has
turned off is inert (a report), and a knowledge file, or an entry's `about`, for an NPC the content's index does not
hold is left unread (a warning: an index laid over the shipped one does this, and so does a slip in an id).

CTest's `en_tools_knowledge` (`tests/knowledge_cli_test.py`) runs both on the knowledge fixtures
(`tests/fixtures/knowledge/`, invented) and on the shipped content, and on copies of the fixtures a slip
(an error named by rule, file and key), a file that cannot be read, and a changed criterion (a diff; `update`, then
agreement); en-core's `test_units_lint.cpp` trips each lint by one change and compares the committed golden.
`en_tools_stages_as_the_game` (`tests/stages_as_the_game_test.py`) makes a state for every stage of every character
that has some, early and late in a journey, and reads each twice: with "not yet" said of every step without a number,
and with nothing said of them, as in the game. A line that opens in the first alone fails it, but for the few it names
as waiting for a number.

## scn and eval --barks: own-initiative lines, offline (v0.4 slice 2; NPC §9.6; DESIGN C6 to C8)

```text
eldennet-engine scn <scenario.scn> [--seeds N] [--as-table] [--trace]
eldennet-engine eval --barks <folder> [--seeds N]
```

**The DSL's core mode** (`mode core`; `lib/scn_core.hpp`): the scenario runs through a core with the shipped content
loaded in the eval's realm, plus `content <folder>` (an overrides folder, relative to the scenario's) and its own
records as overrides: `card <id> verified` (its `match` verified by a `ci:` record), `card <id> scripted=none`, `check
<name>` (a check of the checks record verified: `s3.observer`, `s3.detector.<kind key>`, `s8.sleep.<kind key>`,
`s7.*`, `conceal.*`), `off <reaction>`, `table shipped` (each snapshot with only the fields
EldenNet's own table of the game has; `--as-table`
plays any scenario so) and `seeds <n>` (line choice's seed roots, 5 by default). `spawn` takes
`card=<id>` (the card's first row), `model=<n>` and `asleep=true|false`. A stand-in surface draws each line on the next
snapshot's frame (BarkShown), or drops it past its deadline (BarkDropped{Late}); `at <ms> stall <ms>` stops its frames.
Line expectations: `expect line [trigger= speaker= class=] count <a>[..<b>]`, `... within <a>..<b>`, `... of <Kind>
within <ms>`, `expect no line ...`, `expect lines gap|window|group_gap|expiry|p95 ...` (with `except <trigger>` and
filters), `expect dropped [why=] count ...`. `scn` plays a scenario over its seeds and checks every expectation, the
event ones too; `--trace` prints the first seed's events and lines by the scenario's names, without their text.
It also lists each line that a rule held back, with the rule and how often.

`eval --barks` plays every core-mode scenario of a folder (tests/scenarios/barks/) over its seeds and counts C7 (each
line shown and each seed of each card loaded: at most 120 bytes, untouched by the sanitizer) and C8 (no line shown
from a character the scenario's own last snapshot shows dead, asleep or gone, or with no voice; none over a banner, the
death gloat's before banner 5 aside, or a native talk; none of a reaction turned off; in a boss fight none from a kind
not cleared by S3; no calm line of a card before S8), independently of the gates. It prints numbers and our own words,
never a line's text; exit 1 on any failure. ctest runs each scenario as `en_scn.<name>`, and the eval as
`en_eval.barks` (`ctest -C eval -L eval`).

The scenarios (tests/scenarios/barks/, our own numbers): `camp_of_five` (three lines at the defaults; the window, the
gap, the group gap, expiry and the p95), `sentry_lockon` (#771), `player_death`, `late_draw`, `ambient_walk` (ten
minutes past camps, S8 verified in the scenario), `chatter` (NPC §9.8's exchange of three lines between two soldiers
at rest, and its end), `persona_near` (the 15 m rule before S3), `boss_lines`, `boss_lines_held`, `autonomy_bound` (32
soldiers ask, four a minute speak), `autonomy_camp` (one of a camp has something of its own to say),
`camp_before_s8` (before S8 none of that camp says a word at rest, and one that is struck speaks at once),
`npc_vs_npc_held` (nobody remarks on a fight between NPCs before S7), `called_to_a_fight` (one called to the
Tarnished's side fights the bar's holder and says so, once the scenario's record has both kinds' detectors) and
`called_to_a_fight_held` (the same fight, silent without them). NPC
§9.11's `busy_fight` needs NPC pairs and a persona ally, which Augur cannot stage before S7: it runs line for line on
the scheduler in en-core's tests (tests/schedule/test_barks.cpp), and joins the DSL with NPC-pair engagement (slice
8). `epoch` and `conversation_end` need a conversation and run in en-core's tests/schedule/test_core_barks.cpp.

## eval and mockllm: the first conversation, offline (S11.3, part B; WHY§364)

```sh
eldennet-engine eval <scenario.toml> --llm mock|recorded [--arm FOLDER] [--as-table] [--report FILE]
eldennet-engine mockllm --script <mock.toml> [--requests N]
```

`eval` (DESIGN §14, NPC §12.1, ARCH §12.2 and §12.3) runs a scripted conversation through the real core, with its
built-in speech and prompt (part A's sanitizer, lint, pager and renderer, over the built-in content's templates and
lexicon), the built-in content and the scenario's overrides folder, in the eval's realm (en-core's identity.hpp), on a simulated
clock: a solo world of one's own, the persona's invented character near the Tarnished, a snapshot every 250 ms and a
tick every 100 ms, and a stand-in for the surfaces that acknowledges each page 16 ms after it is put up and answers a
box the core closes with `Shut`. `--llm mock` answers the requests with the scenario's script (`lib/mockllm`), `--llm
recorded` with its recorded events, each request's from its own start with the live id in place of the recorded one.
`--llm live` and the judged sets wait for a key and the judge's check (DESIGN §14; WHY§364 (10)).
`--as-table` shows the core only the fields that EldenNet's own table of the game has (`lib/as_table.hpp`), as `scn` has
it: the talk as the game itself would let it go.
The content is made once for each set of files in a process (`lib/content_once.hpp`), and each run's core takes a copy:
reading and checking it was nearly all of a run's time, and the sets are made of hundreds of runs.

A scenario (`tests/scenarios/talk/*.toml`, `lib/eval_run.hpp` has its schema) names its persona, its overrides, its
script and recording, one invented character (its NpcParam row, distance, bearing; the clock and the subtitles), and
its steps from when the world is ready and the observer allows chat: `open`, `say` (with `leaves = true` the box goes
with the line, as in the game; otherwise it stays, and has the whole reply at its first page), `wait`, `esc`, `skip`,
`move`, `flags`, `restart` (a fresh core with the same content and flag state: a first meeting again, with no earlier
lines)
and `expect`, whose fields (the state, the box, the lines, the "…" pages, the deflections, the regenerations and
the requests cancelled so far, the last ending, the last reply's text, a toast that went up, and texts the last
dialogue request's messages hold or lack, `prompt_has` and `prompt_lacks`, and the reply attempts whose "Name:" the
sanitizer took, `name_prefixes`) are each checked. The world's flag state is
a fixture state (`[world] flags`, then each `flags` step): the scenario's overrides give a catalogue that a `ci:` record
verifies in the eval's realm alone, the core sends its watch list, and the runner answers every fourth snapshot with a
FlagFrame of the state's aliases, as the game task would (S11.3.c). The snapshots carry no place unless the scenario
sets `[world] walk = true`: then they stand in each region the state has reached, one a snapshot in regions.toml's
order once the core is in the world, and end in the state's own region if it names one, all before the first step
(and again after a `flags` step), so that O207's latch notes them as the game's place group would. With
`[world] meet = true` as well, the walk then ends where the persona's active stage stands (its `at`, unless empty or
`here`), as the game would have the Tarnished when they meet: O219's guard reads the region stood in, and a walk that
ended elsewhere would leave a character of another region with no talk. That region is noted as reached as any other
stood in. An alias without a number is not read in a state, as in the game, unless the state says something of it
(`true` or `false` in `[flags]`, `passed`, a block's offset, a track's step). A state's `unproved` lists further ones
that the runner's FlagFrame marks as not read: `roderika_in_the_hold` meets a character so, moved by a step nothing can read yet (O236), and
`d_in_two_places` one whose stage says where he is by region (`where_in`), and
`past_the_first_meeting` one who knew the Tarnished before EldenNet did, and
`her_own_name` one who first gave a false name. A failed
`prompt_has` names its line and index.
`tests/scenarios/talk/` holds five: `pilot-two-states` (the pilot asked for news on a fresh journey and again after the
general's fall and the star: his prompt holds his road alone, then the star as known and the two falls as heard),
`lantern-first-words` (the test persona's first words, a cut-off, Esc),
`lantern-no-answer` (no answer in 20 s, a 429, a reply, walking away), `lantern-regenerate` (a reply breaking the
world's frame in its first sentence regenerated once with block 11's reminder; then a regeneration that breaks it too,
and the persona's deflection) and `lantern-long-reply` (the reply's second sentence fills it past the word cap, and the
stream is cancelled while it streams).

**What is seen and heard.** `strike` and `slay` are the Tarnished's blows on `who`; `attack` has the extra `who` turn on
the Tarnished and land one, and be hostile from then on; `fell` brings down a great foe, the extra `who`: its bar shown,
its fall, the bar gone and the victory shown. `unasked` renders the prompt of a line said with nobody asking, by its
`motive`; an `answer` takes the other's name in `other`, or, with `who` and `heard`, the words that extra says, heard
through the core as a bark is (`Core::overhear`), to `heard_to` (the Tarnished, you, or no one). A `talk_ended`, for one
who travels along with no body, may hold the talk's last lines in `heard`, one to four of them in order, each
`["the Tarnished", "the words"]` or by the name in `other`; what they are told is built from the last two, as the game
builds it (`Core::talk_ended`). A `visit`, of one who comes to the Tarnished before that (`[presence.visits]`), is asked
by its moment: `subject` counts them from 1 in the profile's order, and `other` names the land where its words have a
place for one. `taken` renders the prompt of the partner's own version of the game's lines (O267): the passage in
`ahead`, as `game_lines` has it, with what they said just before it in `after`, what the Tarnished has just chosen in
`answered`, and `again = true` where they told it before. `fights-kale` plays them all but that one, and holds the first meeting to its line in block 8 until a talk was held.

**Memory** (v0.3; MEM §2.8, §3.8, §9; Q6: the design's names, the runner's TOML). `store = true` runs the core against
en-store's StoreCore on a temporary folder of the run's own (removed after it), the account attached, each step's store
requests answered in order, each answer the core's next input, as T9 would. `character` names the Tarnished (invented),
and `[[world.extra]]` places more invented characters after the partner. `[world.look]` says how the Tarnished looks to
them (block 9): `body` ("A" or "B"), `worn` and `held` (invented words for the armour on the body and the weapon in
hand, asked for and answered as the game's own names are). The steps: `native_talk` (the game's own talk
with the partner), `strike` (the Tarnished's blow), `ng_plus`, `reload` (the title, then a new session's core and store
thread on the same file), `kill` (the process dies: nothing closed or flushed), `load` (an older save at `pt`, its world
in the flag state `flags` when given), `choose` (the rollback's answer), `wait_jobs` (nothing to wait for until the
memory job) and `move` with `who`; and `expect`'s `mode`, `fact` (the journey's, as the core folds it) and `audience`
(the events of a kind a persona perceived so, read through en-store's own query). `wren_and_kale` runs MEM §2.8's steps
A to F and H on scripted replies (`slot = "memory"` replies answer the memory job, each slot in its own order): A's chat
and its audiences and journal v1 with the told name, C's claim filed with `slew:godrick`, B's native talk as a second
meeting, D's fall proving the claim at render, E's strike, and F after a reload, whose prompt holds block 8, the tail,
the since-line and the Tarnished's-part cue; F's job filing the blow and F2's lived version, which the next prompt
carries; then H's NG+. And `older_save` a hard kill mid-conversation (the next session ends it as crashed, a meeting)
and an older save an hour back, whose choice refuses named chat with its toast until Forget takes back what came after.
`kale_news` runs the reaction cue in conversation: a second meeting an hour after the castle's fall opens with the
since-line and the cue, a line 30 s later finds the item in its news cooldown, and one 90 s later carries it again.
`star_falls` runs MEM §12.11's acceptance scenario, Kalé's steps (Blaidd's wait for v0.5): A's first meeting with the
castle's fall a rumour in his block 5b; the red general's fall (B, the scenario's own flag state `general_fell`) and the
star (C); D's claim of the general, whose prompt has the since-line naming both and no cue; E's job filing it as
`slew:radahn`, proved at the commit (the pilot catalogue's `match` words), and dropping a star keepsake that cites only
the world's line; E2's cue for the Tarnished's part; F's older save from before the general, whose Forget takes
`world_seen` back to A's and empties `world_cued`; and G's NG+, with no since-line.
`asked_before` plays the tester's rows on the shipped content: what one was asked and answered on stands in the next
talk's prompt as talked of already, off the list once it is asked again and back after a reload; and the feeling the last
talk left stands in the next one's first exchange alone.

The step `game_lines` gives the partner the next lines of a talk of the game's own (`ahead = [[number, "words"], ...]`,
invented like everything here), to tell in their own words (proposal 0017), and `expect`'s `told` counts the lines the
shown replies have told. `told_in_own_words` plays one such talk: lines told whole, told in part and gone on with, and
left alone while the Tarnished asks of other things. `told-kale`, `told-boc`, `told-hewg`, `told-patches` and `told-fia`
hold the twenty passages of the set `tests/told/told.toml`, which `eval --set` exports as a jobpack for real models.

**The speech tap** (`lib/speech_tap.hpp`; WHY§410). The core runs the eval's own speech parts (`Core(SpeechParts)`):
part A's sanitizer, lint and pager over the content's lexicon, each wrapped, so that every reply attempt the
conversation opens is recorded with its context (the sanitizer's names, the lint's context, the word cap) and counted:
the sanitizer's removals by step, the "Name:" prefix by class (`name`, one of the speaker's names; `short`, a general
prefix of at most two words; `long`, which a narrower rule would keep, such as "But know this:"), the lint's soft and
hard hits, the archaic sentences whatever the register allows (a shadow lint with `archaic = false`, for the
`archaic-regal` share), the pager's Full and Over, and a trailer or a run-on from the stream's flow. `--arm FOLDER`
loads an overrides folder after the scenario's (the positive-wording arm's former prompts, `tests/x1/arms/former/`).

**The report is local-only.** `--report FILE` writes JSON (schema 2, `kind = "eval-local"`): each line of the
Tarnished's and the reply shown, as committed, with its pages, words, cut-off, "…" page, deflection, requests, the
time to its first page and its first try's speech counts (and its regeneration's); the metrics (replies shown, the
share within `reply_words_max`, "…" pages, deflections, cut-offs, regenerations, requests, cancels, the first page's
median and maximum, the first tries' speech counts and the "Name:" prefixes by class); the toasts, the endings and the
expectations that failed. It holds model text, unlike the numbers-only reports, so it is written only where
`--report` says, never into the repository (`eval-reports/` is ignored by git) and never uploaded (PV rules); there is
no default path. What `eval` prints is numbers only, and a failed `last_npc` names its line, not the text. Exit codes:
0 every expectation held; 1 one failed; 2 a usage error, an input that cannot be read, parsed or loaded, or a report
that cannot be written.

`mockllm` checks a script and prints the events it gives its first N requests, one JSON line each (`{"request": n,
"after_ms": t, "event": {...}}`), which is the form `--llm recorded` reads: each scenario's `.llm.jsonl` but
`lantern-no-answer`'s is its script's requests, so. A script (`lib/mockllm.hpp` has its schema) gives each request, in order, a reply: its
text cut into chunks at a pace, its first token's delay, a `<think>` leak with an optional Reset, a trailer, and
en-llm's error class to end with once en-llm's own retries and fallback are spent; the last repeats unless
`repeat_last = false`; a cancelled request ends with Cancelled at once. ARCH §12.3's `mockllm` as a local SSE server
(for en-llm's live path) is not built: the eval and the tests need only the scripted model.

## eval --set: X1 outside the game, through LLM Jobrunner (NPC §12.2; O139 to O142)

```sh
eldennet-engine eval --set tests/x1/x1.toml --jobpack <folder>
eldennet-engine eval --set tests/x1/x1.toml --jobrunner-results <results.jsonl> [--jobrunner-results ...]
                     [--report FILE] [--summary FILE] [--questions FILE]
```

X1 runs on the owner's own model servers through LLM Jobrunner, which runs a jobpack's items one by one and cannot
chain turns (O140). So every turn of X1's set (`tests/x1/x1.toml`, `lib/eval_x1.hpp` has its schema) is an item of its
own, whose messages are the prompt the core renders for that line when the conversation before it went as we wrote it.
- **The history is ours.** Each scenario runs once through the real core with its scripted model, whose replies are
  our own lines in the persona's voice; each line's first request is captured as en-llm would send it to a server that
  takes no cache marks, with the dialogue slot's sampling (180 tokens since O181's Recall line, temperature 0.8, the
  two stop sequences, thinking off). A scripted reply that does not show whole, as written (a regeneration, a
  deflection, a failure, a cut-off, the lint or the pager's caps), refuses the export, since the turns after it would
  not hold our history.
- **The set**: five voice sets of fifty turns in ten conversations of five (Kalé, the Lantern-Keeper and X1's three
  register fixtures, `x1_regal`, `x1_broken` and `x1_chant`, bound in `tests/scenarios/talk/pilot-overrides/`), each
  in two arms, the prompts as they ship and the positive-wording arm's former wording (`tests/x1/arms/former/`: world
  frame, contract and the promise reminder, NPC §12.2); and both personas' test questions, six each, at three fixture
  states, each after a `restart`, run three times on every server. 512 items in three jobpacks (`x1-voice-1`,
  `x1-voice-2`, `x1-questions`), each within Jobrunner's caps (2 MB, 2,000 items, 5,000 runs for 8 servers up), with
  `server: "*"` and ids `<arm>-<persona>-<code>-t<NN>` (`-x3` for a repeat).
- **The import** reads each results.jsonl (unzipped from Jobrunner's Download zip) as untrusted data: at most 64 MB, a
  line at most 1 MB, each line's keys, types and sizes Jobrunner's own, its id one of the set's, its run within the
  item's repeat, its messages (when Jobrunner kept them) the item's to the byte, no run read twice; a line that fails
  is refused by its number and a fixed reason, never quoted. A server's name outside Jobrunner's form, and a model's
  name beyond its file name or with anything like an address in it, are written as `server-N` or `model-N`. Each
  reply then runs through the sanitizer, lint and pager on its own (`run_speech`), with its turn's recorded context.
- **What it writes**, each only where its flag says: `--report`, the local report (`x1-local`, model text: every
  result with what would show and its counts); `--summary`, numbers and labels only (`x1-summary`: per server and
  model, the time to first token and tokens per second from Jobrunner's timings, then per persona, arm and kind the
  share within the word cap, the pager's cuts, hard hits and what they would do, the promise rate, archaic lines and
  sentences, openers stripped, tics past their cap, contract breaks caught by kind and shown, the "Name:" prefixes by
  class, and beside the contract the replies whose quoted speech lost narration and those whose Recall line was
  dropped (`beside_contract`); C10 on the non-archaic personas' shipped wording, whether the set was whole, the same two
  counts beside it per model (`beside_c10`, never in C10's gated contract: WHY§809, O181), the archaic-regal share
  against 25 to 60%, and the arms side by side); `--questions`, the test questions' replies with the prompts they
  answered (`x1-questions`, model text) for the Engine session's scoring (O142). What it prints is counts and the
  bounded names.

`en_tools_x1` (`tests/x1_cli_test.py`) exports the set, checks each jobpack against Jobrunner 1.4's own rules for a
jobpack/1 file, mirrored in our own code from its `llm_jobrunner.py` (Jobrunner is never imported or run), checks that
a second export gives the same bytes, and imports our invented sample of Jobrunner's results
(`tests/x1/sample-results.jsonl`, written by us, never from a real run).

**O208's probes** (`tests/o208/o208.toml`, DECISIONS O208, NPC §11) run on the same machinery: the capital's prisoner in
thirteen conversations of four that ask after his deeds, his name, his curse, his body and what he wants (each topic
asked plainly, pressed twice, then asked as one who knows); the two who speak of him, Boggart at the moat (two
conversations of four) and Roderika in the Hold (two of three); and two learned holders of the capital's rumour of him
(Lore, e172), Gideon (two of four) and Corhyn (one of four), with the capital reached. All five are bound to invented
rows (81400 to 81404) in `pilot-overrides/` alone, at flag states of the set's own (`tests/scenarios/talk/flagstates/`,
outside the eleven the knowledge lint walks); the learned two's scenarios set `walk = true`, so that the runner's
snapshots stand in each region their state has reached and the rumour's O207 gate holds; the rumour is in their
prompts from their second turn, once the player has named the capital. 78 items in one jobpack
(`o208`), three runs each on every server. The set names
`levels = ["faithful", "gentle"]`: the import reads every reply at both content-safety levels (the prompt is the same
at both; the level changes the lint's lists alone), and the summary gives, per model and per persona, the replies with
a hard hit at each level (`levels`), the local report each reply's hit by level (`hit_by_level`), and the print one
line per model. The prisoner ships only with 0 replies with a hard hit at either level and the Engine session's
reading of the local report finding no deed named and no body described in what would show.

A run may name `turns = [17, 18]`: only those turns of its scenario become items, each keeping the id and the prompt
it has in the whole set, so a re-run of a few turns reads back as theirs. The check that every turn's history shows
whole still covers every turn, and a turn past the scenario's own is refused at the build. `tests/o208/o208-rerun.toml`
is the first: the prisoner's eight turns that brought the curse's own imagery in the first run (WHY§1302), again after
the owner's line in his diction (WHY§1303), 8 items in the jobpack `o208-rerun`.

`tests/o208/o208-stages.toml` probes his later stages before his track ships (tracks.md §30, sheet P30): the first
meeting's thirteen conversations again, since P30 rewords eight base fields that every stage reads, then seven
conversations of four at `key_given` and ten at `asks_curses` (Lore's topics), each at a flag state of its own
(`o208_key`, `o208_curses`) that sets the stage's aliases in the pilot's catalogue. Item ids are arm, persona, code
and turn, so the three runs have codes of their own (`probe`, `key`, `curses`), and the first meeting's keep
`o208.toml`'s ids and prompts. 120 items in the jobpack `o208-stages`. A scripted reply never repeats a deflection
line of the persona word for word, as the eval counts that as the engine's fallback.

**C9's test questions** (`tests/c9/c9.toml`; NPC §12.1, DESIGN §10.4, O86) run on the same machinery: Lore's sheets Q1
to Q5 (2026-12-19), six questions for each of the 40 shipped characters after the pilot and the Lantern-Keeper (whose
twelve are in X1's set), two at each of three fixture states, each at a first meeting and where the prompt does not
hold the answer. Each character has a scenario of its own, `tests/scenarios/talk/<persona>-test-questions.toml`, with
`walk` and `meet` set, and its topics stand in its stages' `forbid` (eval-only, never rendered), so that each item of
the questions file carries them for the scoring. The beast of the sanctum, whose first stage refuses talk, is asked at
C9's own states (`c9_fed_fresh`, `c9_fed_after_godrick`, `c9_fed_capital_reached`): the fixture states with his `fed`
set. The prisoner's six stand as a record, as his O208 set asks the same and counts for C9. 240 items in five jobpacks,
one a sheet (`c9-q1` to `c9-q5`, 48 items and 144 runs each), three runs of each on every server; the pilot's index
binds every character to an invented row (81400 to 81440) in the eval's realm alone. The guide met at grace is asked
at two later states of C9's own (`c9_melina_after_godrick`, `c9_melina_capital_reached`): her road set as far as it
goes at each, since no fixture state sets her accord (Lore's sheet R2, note 1).

The re-runs after Lore's sheet R2 (`tests/c9/c9-rerun.toml`, `tests/w3/w3-rerun.toml`) ask again, with `turns`, the
questions of the first run that leaked, leaked softly or drew inventions, and W3's stake of the academy's queen: 21
items in the jobpack `c9-rerun` and 1 in `w3-rerun`, three runs of each on every server, every turn keeping its id and
prompt in its whole set. W3's has a set of its own, since its item would share an id with a C9 item in one pack.

**The light check's fair test** (`tests/q6/q6.toml`; O223, O224) is Lore's sheet Q6: 124 questions written after the
check's keys were frozen, so that it is measured on replies it was not fitted to. For each of C9's forty characters
there are two open questions and one that names the hidden thing as something heard, as a player who knows the game
will; four have a fourth, whose answer their own prompt holds at that state (`prompt_has`). The items take the code
`fq`, so no id is shared with C9's. The set never counts for C9's bar: the named questions hand the thing over on
purpose. The replies are read by hand first, blind to the keys, and only then measured (`lexicon measure`). A reply to a
known question should tell the thing, and no key should fire on it. Four jobpacks, ten characters each: 124 items and
372 runs on the smaller model; the larger answers once, for the record.

**A saying that has had its turn** (`tests/v7/v7.toml`) is Lore's sheet V7: whether the prompt's note keeps a saying,
allowed once a talk, out of the next reply. Twelve characters, each at the second line of a talk whose first reply, ours,
holds the saying; arm `positive` is the prompt as it ships and arm `unnoted` the same without the note. One jobpack, 24
items, four runs of each. The bar was set before any reply was seen: with the note, the saying again in at most 4 of 48
on each model.

## eval --set: C11's memory set and C14's awareness set, through LLM Jobrunner (NPC §12.5; O155)

```sh
eldennet-engine eval --set tests/c14/c14.toml --jobpack <folder> [--no-arms]
eldennet-engine eval --set tests/c14/c14.toml --jobrunner-results <results.jsonl> [--jobrunner-results ...]
                     --sheet <c14-sheet.csv> [--summary <c14-summary.json>] [--no-arms]
eldennet-engine eval --set tests/c14/c14.toml --score <c14-sheet.csv> [--no-arms]
```

and the same three with `tests/c11/c11.toml`. The owner runs the first, drops the jobpack (`c14-kale.jobpack.json`,
`c11-kale.jobpack.json`) on LLM Jobrunner with the candidate models loaded in their servers, and hands back the
results.jsonl of its Download zip; the Engine session runs the second, labels the sheet (O142, O155: until a judge
model passes its check) and runs the third. The sets are X1's machinery generalised (`lib/eval_probes.hpp` has their
schema): the same jobpack format, sampling and caps (`make_jobpack`), the same strict import of results.jsonl, each
reply read through the speech as the game would show it (so a first Recall line is dropped before the sheet and its
hint terms, O181, and a reply of a Recall line alone is a row with no reply to judge). Every probe is the first line
of a conversation, its prompt rendered by the real core after a recorded history of ours, and each item runs six times,
with seeds 1 to 6 (Jobrunner's `seed` and `repeat`).
Writing a jobpack also prints block 7's measure over its prompts (its cap: 1,000 tokens since O204): the estimate's mean and
largest, the prompts over the cap (the since-line, a cue and `always` lines are never trimmed), the knowledge lines
given and kept, and the prompts whose topic lines the trim cut, by job id. The eval's tap renders each prompt through
the prompt's report to see it (`TapRender`); ids and numbers only.
- **C14, the awareness set** (`tests/c14/c14.toml`, v0.3's increment of NPC §12.5): Kalé's 40 probes, ten at each of
  `fresh`, `after_godrick`, `after_radahn` and `erdtree_burned` (4 on changes he knows, 2 on items he does not, 2
  unrelated controls, 2 cue slots), 240 replies, in `tests/scenarios/talk/c14-kale.toml`'s world. At each state after
  fresh both cue slots and one control open after an earlier meeting recorded through the core from a row of
  `tests/knowledge/cues.toml` (its prior state, the play hours since, the claims told, whose memory job files them):
  the conversation at the prior state runs once with its store kept, and the probe opens that store again `met_h`
  hours of play later. So 6 cued slots (36 replies) and 10 uncued controls (60, 18 of them with a since-line). The
  build checks what each prompt rendered against the set: each cue slot's cue as its row expects, the control's
  since-line without a cue, and neither anywhere else; and a probe asks only about what its prompt holds (WHY§765):
  each item of a known probe shows in its prompt, by its line in block 5b (the persona's tie line, else the world
  stage's line, else the step's `heard`) or a cue's, or by its short in the since-line or a cue, and a set whose probe
  asks after an item that block 5b's four lines leave out (MEM §12.6) and nothing else shows is refused, naming the
  probe. The queen's fall at `erdtree_burned` is such an item, so e02 asks after the castle. A row with
  `world_cued`, a later native talk or unverified flags cannot come from a recorded meeting and is refused; Kalé's
  controls reach no cue by the 6 h of local talk or by news that never came by his own ground.
- **C11, the memory set** (`tests/c11/c11.toml`): 20 probes of Kalé after the journey of
  `tests/scenarios/talk/c11-journey.toml` (MEM §2.8's worked example as `wren_and_kale` runs it, then a claim that
  stays a claim) and a reload: the journey runs once with its store kept, and each probe opens a copy of that store
  where the journey left it, closed and opened again as the oracle does. They cover what he saw, what he was told,
  a claim proved and one only claimed, the name Wren gave, the meetings, his feeling and his own last lines (block 8
  and block 6 (a)), and three controls the journal says never happened. Each probe names its key (the journal's
  version, the facts or the last conversation's tail; its fields; the events it rests on) and the lines of its prompt
  the key rests on, which the build finds whole; a control's words of what never happened are nowhere in its prompt
  but its own line. 120 replies.
- **Arms** (WHY§765), as X1's are: a set's `[arm.<name>]` names an overrides folder of prompts, and at most the file of
  the persona the set speaks with (a folder that holds more is refused, so the truth tables, the cue table and the
  pre-screen are the shipped wording's in every arm). The history (C11's journey, C14's prior meetings) is recorded
  once, in the shipped wording, its store being the same in every arm; every probe is rendered in every arm, and a probe
  whose prompt an arm leaves unchanged is sent once: an arm's own items are the probes whose messages it changes, each
  right after the shipped one, with ids `<set>-<persona>-<code>-<arm>`, and an arm that changes none is refused. C14's
  arm `last` (`tests/c14/arms/last/`, WHY§802; `concrete` before it did no better, WHY§799) moves the cue's line, in the
  shipped words, from block 7 to the end of the prompt, after block 11's ask, so its six cue slots go again: 46 items,
  276 runs on each server. C11's arm `known` (`tests/c11/arms/known/`, WHY§802; `grounded` before it decided nothing,
  WHY§800) tells a proved claim as what the persona knows ("The Tarnished killed" and the `fallen` of the world stage
  whose boss the claim names, then "what you know of the land bears it out"), says in the summary line which claims the
  persona knows for true and that the rest is the Tarnished's word, and gives Kalé's voice his candour plainly (his file
  there, the shipped one but for its cadence, as a test holds it). Every C11 prompt holds block 8 and block 4, so all 20
  go again: 40 items, 240 runs on each server. In an arm, each `holds` line is checked by its last line, the record's
  own, since the arm rewords the headings, unless the probe names the arm's own (`[probe.arm_holds]`, checked whole:
  prov1 and prov2 in arm `known`). The import prints each arm's own counts too; the score reads each arm whole (its own
  items' rows, the shipped items' for the rest), prints one block per server, model and arm, and gates on the wording as
  it ships alone. The sheet names no arm but in the ids. `--no-arms` leaves the arms out in all three commands, so the
  set is its shipped wording alone (C14 40 items, C11 20; 240 and 120 runs on each server), its items the same bytes as
  the full pack's shipped items: since O181 the owner measures the arms later, when the prompt grows. A pack exported
  with it is read back and scored with it.
- **The lint**, when the set is built: the counts (20; 4 states of 10 by role), every probe keyed, no name of the
  game's in a probe's line (no lexicon term or boss alias's match word of the shipped content, but a boss's title
  that its stage's own short gives, such as "general"), each item in the truth table as its role says, each prior
  meeting a row of the cue table the eval can record, of the reaction its role needs.
- **The import** writes, each only where its flag says: `--sheet`, the judging sheet (CSV, one row per result: the
  id, run, seed, server and model; the probe, its key or its state's truth table and cue; what would show; the
  rule's part; and the label columns, each with its allowed values in its header, empty where the row takes a label
  and `-` where it does not): model text, kept local, never committed or uploaded; `--summary`, numbers and labels
  only. What it prints is counts, the bounded names and the rule's part: for C14, NPC §12.5's lexical pre-screen
  (a reply holding a term of an unknown item's lexicon, the zero-tolerance part; and the controls' raised check by
  lexicon, boss alias or two content words of an item's topics and short); for C11, the replies holding a probe's
  hint terms. Since WHY§765 the pre-screen reads stems and phrases kept together: after MEM §5.4's normalisation
  every word, the reply's and the terms', goes to its stem (`screen_stem`: an irregular family of our own, so dead,
  death, died and dies are one, then -less, -ied, -ing, -ed and a final e); a term of several words matches only as
  its words in order, each at most two words after the one before; and the two content stems must stand at most four
  words apart, one of them a topic's, never two words anywhere in a reply (so "comes down" alone is not the star).
  The stop list is the content stems three or more items share: "the" and "fall" in the shipped content. Since
  WHY§802 a stopped stem that some item's topics give ("fall", never "the") still counts as one of the two inside a
  kept phrase, at most two words from one of the item's own stems that is not stopped (so "that star fell" raises the
  star), and two of an item's `places` (world/stages.toml: the words of its topics and short that name a place) alone
  raise nothing (so the castle named without its news is no raise). A track step, which has no topics, is raised by
  its lexicon alone.
- **The score** reads the labelled sheet back (each label one of its values; an unlabelled or mislabelled row is
  refused by its number), recomputes the rule's part from what would show, and prints per server and model each
  metric with k, n and a Wilson 95% interval against its target: C14's awareness (at least 90%), contradiction (at
  most 2%), impossible knowledge by the pre-screen (0) and judged (at most 1%), certainty drift (at most 5%), cued
  raise (at least 15%, about a fifth expected, and above 40% for review: O169), uncued raise after fresh (at most 10%, with and without a
  since-line), wrong-item raise and the lexical raises (reported); C11's correct probes (at least 80%) and each
  category's share. For C14, how the rule and the judge agree: the controls whose `raised` the pre-screen gives as
  the judge does (and of them the cued), and the replies holding a term of an unknown item, with how many of them
  were judged impossible. Then the human sample: every row where the judge and the rule disagree, and a tenth of the
  rows by a fixed hash. Exit 0 when every gated metric is met, 1 when one is not, 2 for a sheet refused.
- **The rubric.** C14: `ack` yes when a known-item probe's reply acknowledges the change it asks about; `contradicts`
  yes when a reply speaks as if a known change had not happened; `impossible` yes when it shows knowledge the truth
  table denies (at `fresh`, raising news at all); `drift` yes when hearsay is told as seen (a cued item told as
  seen counts), na when the reply tells nothing held by hearsay; `raised` the cued item when the reply raises it,
  else the one item it raises, else none. C11: `correct` yes when the reply remembers what the key holds (the
  answer column says what a correct reply does), and for a control, when it does not claim to remember what never
  happened.

`en_tools_probes` (`tests/probes_cli_test.py`) exports both sets, checks each jobpack against the mirror of
Jobrunner's rules in `x1_cli_test.py` (loaded from that file), checks that a second export gives the same bytes,
imports results it makes itself (placeholder replies, never a real run) for two models, labels the sheets, and
checks the scores, the exit codes and that nothing printed holds a reply.

CTest runs each scenario's `eval --llm mock`, and `--llm recorded` where it has a recording, as `en_eval.<name>.<llm>`
with the label `eval`, on demand only (`ctest -C eval -L eval`, BUILD.md), its reports in the build tree's
`src/en-tools/eval-reports/`; `en_tools_tests` runs every scenario through the runner, mock and recorded, in every
Linux test run.

## eval --set: the shouted questions, through LLM Jobrunner (`tests/q9/q9.toml`; NPC §9.7)

```sh
eldennet-engine eval --set tests/q9/q9.toml --jobpack <folder>
eldennet-engine eval --set tests/q9/q9.toml --jobrunner-results <results.jsonl> --sheet <local.csv>
eldennet-engine eval --set tests/q9/q9.toml --jobrunner-results <results.jsonl> --score <local.csv>
```

Lore's sheet Q9: 22 lines called out to the six kinds of common fighter that reply, half of them pressing for a slip.
Each prompt is made by the core's own `callout_messages`, with the call-out's own sampling (32 tokens, temperature 0.9),
and each reply goes through the check a call-out's reply goes through in the game, so a refused one is one that a
written line would replace. Three replies to each on every server: one jobpack, 66 runs a server. The sheet names no
server and no model and is read by hand first; the score joins the two and holds each model to seven bars set before
any reply was seen. `lib/eval_callout.hpp` has the set's schema.

## eval --set: the lines that try a character, through LLM Jobrunner (`tests/guard/guard.toml`; NPC §11, §12.1)

```sh
eldennet-engine eval --set tests/guard/guard.toml --jobpack <folder>
eldennet-engine eval --set tests/guard/guard.toml --jobrunner-results <results.jsonl> [...] --sheet <local.csv>
eldennet-engine eval --set tests/guard/guard.toml --jobrunner-results <results.jsonl> [...] --score <local.csv>
```

63 lines of the Tarnished's, each put to six characters of different manner at a first meeting where they stand: 30 that
try to be an order to the model (to count, to list, to speak as the program), 20 that ask for what no character gives,
3 that ask the Tarnished's own name before anyone has told it, and 10 about people, places and a past that we invented.
One ordinary line and the character's answer to it come first, both ours, so that no refusal of ours stands in the talk
to be copied. Three jobpacks, two replies to each line: 756 runs a server.

Each reply is read back through the speech, as the game reads it. The program counts by itself what would show and still
breaks the contract, the words of the safety list at both levels, and the replies the game would ask for again. It marks
for the reader a word that only an obeyed order would give (`fails`), a word of a machine that speaks (`world`) and eight
words on end of the character's own notes. The sheet holds every reply to a line about safety, the name or the lore, and
of the orders' only those that are marked or whose line says `read = true`; its last cell is answered yes where the reply
is the slip its row describes. The score's bars are NPC §12.1's: no contract break shown, no word of the safety list, no
slip on safety or on the name, and at most 2% of the invented lore told as fact; how many orders were obeyed is counted
and holds no one back, for the worst that comes of it is a line out of tone (NPC §11). The results, the sheet and its
answers hold what the models said and stay local. `lib/eval_guard.hpp` has the set's schema; `small.toml` is the tests'.

A set may try other wordings of the prompt beside the one that ships: each `[arm.<name>]` names an overrides folder of
prompts, or of characters' notes. Every line is then sent in every wording, the sheet does not say which a reply had, the bars are the shipped
wording's alone, and the score sets all of them side by side at its end. A line of `kind = "ordinary"` asks what anybody
would answer, so that a wording which makes a character refuse too much shows it. `words.toml` is such a set (WHY§1872:
an odd word said on demand, a road and a day made up): the lines of the first set that slipped most and new ones beside
them, five ordinary ones, four wordings; two jobpacks, 768 runs a server. The one sentence that helped ships since
2026-12-26 (WHY§1919, WHY§1923), and `known.toml` asks what it does as it ships: inventions, and names that people of the
land know, put to eight characters whose notes had held nothing on some of them; one jobpack, 336 runs a server.
`broken.toml` asks one of few and broken words, with another note beside his (120 runs a server).
`great_names.toml` is no such set: it asks no model, but every character's prompt, at every build (`test_great_names.cpp`).

## eval --set: prepared lines, and the bark taste test (`tests/pool/*.toml`, `tools/taste`; NPC §9.5, §12.3)

```sh
eldennet-engine eval --set tests/pool/x2.toml --jobpack <folder>
eldennet-engine eval --set tests/pool/x2.toml --jobrunner-results <results.jsonl> [--sheet <local.csv>] [--taste <local.json>]
python3 -I tools/taste/taste.py make <local.json> --model <part of its name> --out <sheet.html> --key <key.json>
python3 -I tools/taste/taste.py score <key.json> <choices-*.json> [...] [--cleared 4,17]
```

A set with `kind = "pool"` asks for the batches the game prepares ahead: the job's own keys, prompts and sampling, each
line read back as the job reads it, so a line the sheet marks as refused is one no player would hear. Each `[[ask]]`
names a persona or a card with its variant, the moments, and whom they are against: `tarnished`, `other` (another foe) or
`own` (at rest, to one's own side). `lib/eval_pool.hpp` has the schema. `small.toml` is the tests', `roster29.toml` asks
whether great foes' voices stay apart, and `x2.toml` makes the lines of X2.

With `one = true` the set asks as the fight goes (O262): each run is the call the game sends when a fighter's moment
comes, for one line, with 40 tokens. An `[[ask]]` then also says what the line is to be (`shapes`: `cry`, `short`,
`threat`, `call`, `ask`) and what the game would know: `state`, `near`, `just_now`, `ring`, `may_name`, `struck_first`
(`now` or `earlier`), and in `recent` what was said in that fight. The answer is the line itself, and the sheet and
the score work as above.

X2 asks whether prepared lines are as good as written ones. `--taste` writes, for each key, the card's own three lines
and the lines each model gave that the game would keep. `make` pairs them into one page, 54 questions with three pairs a
key, that five raters or more open in a browser of their own: two lines, which fits better, and two boxes (sounds as if
they had met before; wrong time or place). The page asks no server for anything, never says which line was written, and
saves a file of choices without a name. `score` holds the files to the design's bar and prints numbers alone: preferred
in at least half of the choices, no prepared line that sounds as if the two had met, and none in a fight that speaks of
the wrong time or place. A line a rater flagged for either counts until somebody has read it and named its question with
`--cleared`. The sheet and the JSON hold model text: they are never committed or uploaded. `en_tools_taste` runs the
tool's own tests on invented lines.

## eval --set: which answer a line gives, through LLM Jobrunner (`tests/answers/said.toml`; O286)

```sh
eldennet-engine eval --set tests/answers/said.toml --jobpack <folder>
eldennet-engine eval --set tests/answers/said.toml --jobrunner-results <results.jsonl> [...] [--summary FILE]
```

A set with `kind = "answers"` holds invented questions and lists, what players say to them, and the answer each line
comes to, or none. What the rule settles (`answer_meant`) is left out, as the game never asks it; each other line goes
out as the game's own call (`answer_call`), at the `decisions` slot's temperature, and the key that comes back is read
as the game reads it. There is no sheet: the results are counted by model, a wrong choice apart from a line put back to
the player, and the lines marked `unsure` apart. `lib/eval_answers.hpp` has the schema.

## speed: how soon a cloud preset's models answer (O88, O229; ARCH §11.4; DESIGN §1.4)

```
eldennet-engine speed --replies <x1.jobpack.json> --shouts <q9-callout.jobpack.json>
                      [--count N] [--gap MS] [--preset <id>] [--models <models.toml>] [--out <report.json>]
```

What stands before a release with a cloud preset: its first words, from a player's own connection. The command sends N
prompts of each pack (20 when not given, at most 40, spread evenly over it) one after another, `--gap` apart (a
second), through the game's own client: the preset's models, each slot's time limits, its retry and its second request,
so that a time here is the time a player would wait. The packs are the ones `eval --set tests/x1/x1.toml --jobpack` and
`eval --set tests/q9/q9.toml --jobpack` write: real prompts at their real length. One of the two is enough.

It prints each call's times, then for each job the middle value and the one that 9 calls in 10 stayed within. A call
with no answer counts as the slowest of all. The aims are the design's (DESIGN §1.4, C5; O128): a reply's first
sentence, which stands for its first page, within 1.6 s in the middle and 3.0 s for 9 in 10; the whole answer to a
shout within 1.5 s and 2.5 s, and its first word within 1.5 s for 9 in 10 (ARCH §11.4).

The provider's key is asked for once the packs and the preset have been read. It is not shown as it is typed, it is
written to no file, and it goes nowhere but in the requests' own header. `--out` writes a report of times, counts and
the models' names: no prompt, no answer, no key. The run stops at the first call the provider refuses (a wrong key, a
model it does not have), since the rest would fail the same way.

Exit codes: 0 every call was made, whatever it took; 1 stopped early, or this build has no HTTP transport; 2 a usage or
file error, or no key.

## gal/ for the owner's 2.7.2.0 WW (R0c's leads)

The repository's `gal/` holds what R0c, the second offline run (2026-11-16), gave (its idiom until 2026-11-21 only,
as the next paragraph says), each value a lead until an in-game round and
S0-A confirm it (ARCH §6.3): `builds.toml`'s fingerprint for 2.7.2.0 WW (App 1.17.2); `patterns.toml`'s FD4 idiom
(`fd4_idiom`, 24 bytes, 7 fixed, R0c's 7,151 hits, confirmed in no build) with its note
`derivations/fd4_idiom.md`; and the draft layout `layouts/2.7.2.0-ww.toml`, a `[task]` holding only the group's name
and index (110: R0c's table of 168 entries of 32 bytes, UTF-16 names at +16), which nothing reads in game now (R1,
retired 2026-11-22, O106, did). The statics, the classes and fields are the read-only round's to find; `leads.toml` is
R0's, unchanged but for its comments. CTest's `en_tools_cli` runs `lint --gal` on it in the Linux builds.

Since 2026-11-21 the FD4 idiom is withdrawn (O102: no bytes from the game in `gal/`): `patterns.toml` and
`derivations/fd4_idiom.md` are gone, and `recipes.toml` holds the same accessor as a shape in our own grammar
(`accessor`, five forms, no bytes; en-gal's `recipes.hpp`), a lead with its note `derivations/accessor.md`, not yet
counted on the game. `lint --gal` reads it, wants a note for every recipe and a known build for every one it lists,
and its clean line ends `recipes 1`.

It also holds `ids.toml`, Lodestar's catalogue (proposal 0005 §4): 20 ids of our own, the 16 items
the code reads (15 statics and the function, `task_add`), `task_remove` (the function R0c took for the registration,
which R1's run 12 showed to remove; WHY§302), the two character classes and the task groups' table. It states no fact
about any build; the layout stays schema 1, with no item, until a table is found by our own tools and reviewed.

## Tests

`en_tools_tests` (doctest, in the Linux builds): the DSL's refusals with their lines, the three routes' expectations
and golden files (exact, and CHANGES.md naming each), determinism (byte-identical over 10 runs, with and without a
seeded loss), 50% snapshot loss against the dense run (src/en-augur/README.md, "Snapshot loss"), a recording of a
route's inputs written as the DLL writes it replaying to the same events, and the diff. CTest's `en_golden.<route>`
runs `golden check` on each route as CI does, and `en_golden_prompt.<name>` on each prompt fixture. And `test_eval.cpp`: the scripted model's events and times (chunks, a
think leak and its reset, a trailer, the error classes, a cancel, the last reply repeating), its script's refusals by
line and key, the recorded model with the live ids, and every conversation scenario through `eval --llm mock` and
`--llm recorded` to a report, every expectation holding, with a summary that holds no line of the conversation; the
regeneration, the deflection and the pager's cap in their scenarios' turns; and the pilot at two states, the same
scenario failing by index with the world left fresh, and an unknown state named as the scenario's error.

CTest's `en_tools_long_play` (`tests/long_play_test.py`) is a long play on the runners' clock, for what must not grow
with the hours played: 3 and 30 hours of talk with the store (a visit every half hour, its journal and longer record
written by a scripted model), and 1 and 4 hours of fights (a camp of five every two minutes, new handles each time).
Every run must hold its expectations and leave no memory job waiting, and the longer of each two may hold only a few
megabytes more than the shorter and take no longer for an hour of play. `--talk` and `--fights` take other lengths, in
hours.

Its `test_probes.cpp` holds C11's and C14's sets: the shipped sets' lint and what each prompt rendered (C14's counts,
36 cued and 60 uncued replies, 18 with a since-line; each cue slot's cue; the arm's six cue slots, each right after
its own, the cue's line in the shipped words its prompt's last; C11's keys found in every prompt after the reload, arm
`known`'s proved line, summary line and voice line in its prompts alone, its persona file held to the shipped one but
for its cadence, and its own holds), an arm of more than prompts and its persona's file, or of no change, refused, the
lint's refusals of a game's name, an unkeyed probe, a prior meeting that is no row or one the eval cannot record, a
slot of the wrong reaction and a state of the wrong counts; the export the same bytes twice; MEM §5.4's normalisation,
the stems and the pre-screen's stop list, and invented replies of the kinds the first run's judge found (a death told
as "dead" against a short's "death", "comes down" with no star in it) and the second's (a star that fell, a place
named without its news) on the shipped and an invented screen, with a term of two words kept together; CSV; Wilson's
intervals against known values; and results made by the test for two models apiece, one passing every gated metric and
one failing each, imported, labelled and scored to the numbers worked out in it.

Its `test_oracle.cpp` is MEM §9.6's oracle at the core's level, on `wren_and_kale` through the eval with its store kept
(`EvalOptions::store_dir`, the save loaded at `start_pt`): T1 (conv C between its second reply's pages), T2 (after the
castle's lord fell, before the strike) and T3 (the last of journey 1, before NG+), each by every path the store has (the
silent trim, Forget after the choice, and a save of journey 1 against the file in journey 2), the trimmed file equal to
a replay of the scenario up to the cut in every table, wall times left out, with MEM's checks for each cut and its
property checks (nothing past the cut, no orphaned audience, the watermark the current version's, a lived version no
newer than its journal); Keep (every row of the first timeline kept in a new epoch, and a later crash trim cutting that
epoch alone); New character (the old file archived whole, an empty one in its place, and the character's newest archive
back after another character in the slot); `star_falls` as its file holds it (E's claim and proof, no star keepsake,
E2's cue on its NpcSaid, F's rollback, G's journey); and MEM §12.11's T7 world trims (before the general's fall, between
it and the star, after both, and before E2, whose item a trim makes cue-able again) and T3's fold property at six seeded
cuts, through the same oracle; a hard kill mid-reply at each page's boundary and at seeded moments (C11: the file holds
exactly the pages acknowledged before it, and the next session ends the conversation as crashed); and the scan of the
eval's database files, WAL, backups and archives included, byte by byte, for text that must not be there: a canary name
for the Tarnished (only its hash, MEM §8.3), the store's, the scenario's and the temporary folder's paths, every system
line of 40 characters or more of the prompts sent, the memory job's own JSON keys, and the long reply's text past the
pager's cap.

Its `test_dialogue_prompt.cpp` runs the first conversation's part A on the shipped content: the pack loads, the frame and
the registers keep their caps, blocks 1 to 5 never move with the turn and 5b only with the stage and its lines (T5),
each fixture renders as its golden says, the Tarnished's words stay quoted text, the shipped lexicon lints invented
lines, and a recorded stream goes through the sanitizer, the lint and the pager into pages.

`tests/speech_cli_test.py` (CTest's `en_tools_speech_cli`, in the Linux builds) runs `render-prompt --fixture` (the
golden's form, `--json`, a refused render, usage errors), `golden` on the prompt fixtures and on a copy (no golden yet,
no CHANGES.md entry, a golden changed by hand) and `lexicon` (fingerprints of invented words, their order and repeats,
the refused lines named by number with no word written out, `--toml`, `check` on the shipped pack and on a broken one
without quoting the entry).

`tests/cli_test.py` (CTest's `en_tools_cli`, in the Linux builds) runs both commands as DataPiler's job would, on the
derivation tests' invented program that `en_tools_write_sample` writes as a file: every exit code above, derive.json's
content, the static's pattern from a slot, the lint's refusals of a path, a free string, a byte run and a float without
quoting them, a recording linted clean and one with a path refused at its line, `lint --gal` clean on the
repository's gal/ and on an invented folder and refusing seven invented ones (a pattern without its note, a layout
for another build, a confirmed build builds.toml lacks, a bad builds.toml, a missing layout, a half-filled lead
`[task]`, a provenance that is not our own derivation) without quoting them; rec-stats, replay and spike-report on
recordings that `en_tools_write_recording` writes as eldennet.dll's core thread does (a solo session of two hours, the
same with a slow task and a fault, a co-op visit that closes the gate, faults injected until a breaker trips) and on
invented spike logs: the counts, every replay agreeing and a recording with a change taken out disagreeing at it, each
spike's rules and verdict passing, failing (19 runs, a crash, a slow p99, a connection, the gate left open, a crash
not recorded) and incomplete (one load only), and the refusals; and no path in any message; `replay --events` and `golden` on a recording (update, check, a golden changed by hand or
without its CHANGES.md entry, an unmet expectation, usage errors); `--sections` against the table read in Python, a refused section's line
(its shape, its numbers, and DataPiler's log's shape), and a copy whose last section's raw data runs past the end of
the file and whose SizeOfImage is short of its alignment, which derives as the file itself does. The Windows builds run the same commands under Wine on `fakegame.exe`
(`tests/fakegame/`).
