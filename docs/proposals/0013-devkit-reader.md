# Proposal 0013: the devkit's reader

**Status: accepted by Engine with the changes now in it, 2026-12-22 (roadmap S7.11.c and d; O73 to O75, O79, O102).
The key check and the match are built, and both passed whole on the owner's PC the same day (§9.1, §9.2); the first
version (§12) ran there too, and the second run confirmed the rest of it (§12.3). §13 is agreed by Engine (K440), and the
reader's side of it is built. §14 is built (Engine's go-ahead: K452) and ran on the owner's PC (§14.7), and so did §15
(§15.5), §16 (§16.7) and §17 (§17.6). §18, icons, is built with its page (§18.8, §18.9), and so is §19, characters' models,
in the game's own colours (§19.7, §19.8); both wait for a first look at the real game's. Of §20 the reader follows the
game's own talk as it goes on (§20.13, §20.14). §21, voices, is in use since prealpha.12 (§21.7 to §21.10). §22 is built as
far as it was worth having (§22.5), and §23 waits on `test/own-words` for the package after prealpha.14.
§25, what a person's list holds (O285), is built, and no real list has been read yet.**
A bare §n is a section of this proposal. Proposal 0002 §2 holds what is decided about the devkit; this one settles how
its reader is built. Every layout named here is a lead until the owner's own files confirm it (O48): those of §3 to §8
and of §12 are confirmed.

## 1. In short

- One C++ library, `en_devkit`, finds a file in the game's archives by its path, decrypts it, unpacks it and hands the
  bytes to its caller in memory. It writes nothing of the game to disk and holds no code that reads the game's memory.
- Its cryptography is our own code: two small published algorithms, checked against published vectors. Oodle is the
  copy in the player's own game folder. No new library is added at first (§4).
- The whole reader rests on one thing nobody has tried: finding the archive keys in the game's executable. A small run
  on the owner's PC should answer that first, before the rest is built (§5, §9.1).

## 2. Where it sits

| | |
|---|---|
| Code | `devkit/include/en/dk/`, `devkit/src/`, `devkit/tests/`; fuzz targets as `fuzz/dk_*/` beside the others |
| Library | `en_devkit`, namespace `en::dk`, under `en_dll_module`'s rules and `en-gal`'s lints (ARCH §2.4): `Expected`, nothing thrown |
| May link | `en_proto` and `en_gal`'s offline part (the PE reader, the report writer). A configure-time link rule holds it there, so it cannot link `en_gal_game`: "never the game's memory" is a property of the build. Casts only for the Oodle export's address and Win32's own handles |
| Linked by | `en-tools` now; `eldennet` and `en-launcher` when they use it |
| Commands | `eldennet-engine devkit keys`, `devkit check`, in the pattern of `lodestar`. This replaces the separate `eldennet-dk` of proposal 0002 §2.5. *Since 2026-12-22:* also `devkit map` and `devkit text` (§12), and each takes `--installed` in place of the executable: the game the launcher would start, found with the launcher's own code. So the commands, and they alone, link `en_launcher_core` (y1.38) |

## 3. The parts and the interface

| Part | Does |
|---|---|
| `install` | Takes the game's folder. Pairs each `.bhd` with its `.bdt`, there and one folder down, and numbers them. No list of the game's files is carried |
| `file` | Reads at a position, sharing the file for reading, writing and deleting, so it never stands in the game's way. Tests give it bytes in memory |
| `keys` | Finds the archive keys and proves them (§5) |
| `rsa`, `aes` | The RSA public operation, and AES-128 decryption. Neither can sign or encrypt |
| `archive` | The decrypted index, the path hash, and reading one entry with its encrypted ranges |
| `dcx`, `oodle` | The compressed container, and the player's own Oodle library behind an interface that tests replace |
| `bnd4` | A binder's list of inner files, as views into the caller's bytes |

```cpp
Expected<InstallFiles, Fault> open_game(const std::filesystem::path& executable);  // it and the archives beside it
Expected<Install, Fault>   open_install(InstallFiles, const Limits&, StopToken);   // finds the keys, opens no index whole
const std::optional<Fault>& Install::fault(std::size_t archive) const;             // why it can't be used, if so
Expected<Entry, Fault>     Install::find(std::string_view path, StopToken) const;  // sizes and the archive's number
Expected<FileBytes, Fault> Install::read(const Entry&, StopToken) const;           // decrypted, still packed
Expected<Bytes, Fault>     unpack(std::span<const std::byte> dcx, Unpacker&, const Limits&);
Expected<Binder, Fault>    open_binder(std::span<const std::byte>, const Limits&);
ModState                   mod_state(folders, path);                               // §7
```

The caller brings the path, for example from a map's number, and decides what to do with the bytes. The library has no
call that lists names (the index holds hashes only) and none that writes a file. An `Install` starts no thread and may
be read from several. No call of it belongs on a thread of the game's, and the headers say so (K348).

*Amended 2026-12-22, as built:* no index stays in memory (§5), so there is no `drop`, and an archive has no state but
its fault. An expansion that isn't installed has no files and therefore no number. `FileBytes` says where the file's own
size came from: the index, the packed file's own header, or nowhere, and then the filling at its end is still on it.

## 4. Cryptography and decompression

| Need | Choice | Why, and what was set aside |
|---|---|---|
| RSA, public operation, 2048 bits | Our own, about 150 lines | It protects no secret here: it opens a file, and a mistake shows as a failed check. EldenNet already has its own BLAKE3 on the same terms. Set aside: Mbed TLS (Apache-2.0 or GPL-2.0+) and OpenSSL (Apache-2.0), large for one operation; Windows' own CNG, which the Linux tests, sanitizers and fuzzers could not run |
| AES-128, decryption by block | Our own, checked against FIPS 197 and SP 800-38A | The same. If it is too slow for the map, the processor's AES instructions come next |
| Oodle (KRAK) | The player's own `oo2core_6_win64.dll`, loaded by its full path from the game folder, never copied | Decided (O74). DataPiler already calls it on the owner's PC (WHY§72). Windows only |
| zlib (zlib licence), Zstandard (BSD-3-Clause, or GPL-2.0) | Not yet | Both licences read, and both fit. The match counts which packings the files use (§9.2), and a library is added only for one EldenNet needs |

## 5. The keys

**What we look for.** Each archive's index is a run of 256-byte blocks encrypted with RSA, and the game must hold the
public key that opens them (a lead, ER08 §4.1). Three searches of the executable file, the cheapest first, none with a
byte of the game in it:

1. the usual text form of an RSA public key (PEM), with its label or without, in 8-bit or 16-bit letters;
2. the usual binary form (DER, as PKCS #1 publishes it: a sequence of two whole numbers, the first of 2048 bits);
3. if neither gives a key, a trial: every 256-byte number in the file that could be such a key, in either byte order,
   is tried on the first index still closed. After a hit, its surroundings are searched for the others' keys; then the
   next index still closed is tried, while time is left.

**The exponent.** An RSA key is that long number and a second, short one, the exponent. Searches 1 and 2 take whatever
exponent the key carries. The trial finds long numbers only, so it has to assume one: it tries 3, 5, 17, 257 and
65537, which share one chain of squarings.

**The trial's time.** A real key's number has no small factor and looks random, so a number that divides by a prime
below 256, or holds one byte value more than 12 times, is dropped first. The rest take about 65 µs each with our own
arithmetic, measured in this container on a busy machine. An 80 MB file of random bytes, the worst case, would take
some 13 minutes of one core, or three to four shared by four. Samples of a large real program (a browser) came to 24
seconds of one core for the same size.

The trial exists in the `keys` command alone, never in the DLL or the launcher. If it is the only search that finds the
keys, the run says how they lie (byte order, alignment, even spacing or not), and I write a quick search from that
before going on.

**What "none found" means.** Only this: the file holds no key in either usual form, and no 2048-bit number, written
plainly in one of the two byte orders, that opens an index with one of those five exponents. A key that is packed,
encrypted, split up, made while the game runs, of another length or with another exponent would be missed. The index's
own blocks are read as big-endian numbers, as RSA's standard writes them. The report says which searches ran to their
end, and whether each index's size is a whole number of 256-byte blocks, which is the sign that the length is right.

**The proof.** A candidate is a key only if it opens an index whole: every block comes out with the leading zero that a
right key gives (a wrong one passes a block about once in 185, for each exponent), the result begins as an index does,
and every entry lies inside its `.bdt`. We hold no key to compare with, and need none.

*What the key check showed (2026-12-22):* search 1 finds every key. Their exponent is none of the trial's five, so the
trial would have missed them all: it is no safety net for an update that moves the keys, and "none" from it proves
less than it seemed.

**When.** `open_install` finds the keys once, by searches 1 and 2, and pairs each with its archive on that index's first
blocks. An index is opened and proven whole when a path is first looked up in it, and the caller may drop it again.
Only the commands open them all.

*Proposed 2026-12-22, agreed by Engine the same day (K348) and built:* a look-up opens only the blocks it needs. Opening the largest index whole takes up to
four seconds of one thread on the owner's PC, and a path that no archive holds would open all seven, ten seconds in all.
Each block opens by itself, so a look-up can open the header's, the bucket's and the entry's blocks alone, about half a
dozen, in about a millisecond. Each of those still has to give the leading zero, and the entry still has to lie inside
its `.bdt`. No opened index then stays in memory, so `drop` goes from the interface (§3). `devkit keys` goes on opening
and proving each index whole.

*Later (2026-12-24, devkit.18):* one caller may keep some of it. DataPiler's library asks for 32,217 numbers of maps in seven
archives, and each look opened a bucket's and its entries' blocks anew. With `keep_rows()` the blocks that hold the table of buckets
and the files' rows stay open, from when a look first needs them until the install is closed, and are wiped then. A block opened
only for a digest or a file's key is still not kept. Nothing else asks for it: not the dashboard's reader, and not the commands (§15.12).

*Engine's conditions, all built and tested:* the header is checked once for each archive. A row, an entry and a digest
that lie over a block's end are read, and so is a bucket that ends with the index. A block that doesn't open, or an
entry outside its `.bdt`, is a fault of its own (`damaged`), never "no such file"; a path is `not_found` only when
every archive was asked and none refused.

**What happens to a key.** It lives in one object with no way to read, print or copy it out, is wiped when the install
is closed, and is found again at each start. No file, log or report holds a key, a digest of one, or its place.

**If none is found**, the work stops and the owner gets the options. Those I see today, none chosen: the player unpacks
the few files the map needs with a tool of their own, and EldenNet reads those; or EldenNet in the game finds the keys
there, for its own use, which would amend O75. Built-in keys are not an option.

## 6. Limits

| | Limit |
|---|---|
| Index | 64 MiB, 500,000 entries (the whole game is said to have about 131,000 files, ER08 §4.1) |
| One file | 512 MiB stored, 1 GiB unpacked; a caller sets its own, lower |
| In the game | One file in flight, 64 MiB a file, 192 MiB in all (stored, unpacked and views together), until the map's reading is measured. The caller is one worker of the shell's own, below normal priority, started when the map needs a file and ended afterwards; never the store's thread |
| Binder | 50,000 inner files, names of 1,024 characters, 4 binders deep (DataPiler's own limits) |
| Time | Every read checks the caller's stop token at least once per MiB. The trial stops at 4 minutes and says that it was cut |

Every size is checked against what is really there before memory is asked for, with checked arithmetic.

## 7. How it fails

A `Fault` is a kind and a few numbers: `not_found`, `busy` (another program holds the file), `io`, `malformed`,
`damaged`, `too_large`, `unsupported`, `no_key`, `no_oodle`, `stopped`. `malformed` is a file that isn't what it should
be; `damaged` is one whose own statements don't hold together. Its text never holds a path, a name or a byte of the data.

One archive that does not open leaves the others usable, and an expansion that is not installed is no fault. The library never retries. In the game a fault turns off only what needed the file: the map falls back to
GraceUI's drawn base (WHY§56).

**When a mod replaces a file (WHY§1165).** The reader reads the install's archives and nothing else, and every result
says so. It never looks for a mod loader's files or profile by itself (O47). A caller may name mod folders the player
gave in EldenNet's settings; `mod_state`, a call of its own, then answers whether such a folder holds the same path:

- `as_installed`: folders were named, and none holds this path;
- `replaced`: one does, so the game may run other data than was read;
- `not_checked`: no folder was named.

Whether the map should then draw the mod's file is a question for the map's own step (S7.9.c), not for this one.

## 8. Tests, with no game file

- **Archives of our own.** A writer in the tests makes small archives, DCX files and binders of invented bytes, with an
  RSA pair built when the test runs, so no key file is ever committed. Keys are planted in an invented executable in
  all three forms, with decoys beside them.
- **Oracles that are not ours.** AES against the published vectors; RSA against Python's own arithmetic.
- **A stand-in Oodle**: a small DLL of ours with the same export, for the Windows builds under Wine; an `Unpacker` in
  memory elsewhere. The file part is tested under Wine with another program holding the file open.
- **Hostile input.** A fuzz target for each parser (`dk_keys`, `dk_index`, `dk_dcx`, `dk_bnd4`), and every truncation
  and every size field of the small archives, under the address, undefined-behaviour and thread sanitizers.

The writer and the reader share one understanding of the formats, so these tests show that the reader is sound, not
that the formats are right. Only the owner's files show that, which is what the runs are for.

## 9. The runs on the owner's PC

Each is one zip and a double-click, which opens Windows' file window to point at the game. The README and the first
run show the disclosure (proposal 0002 §2.4). One small file comes back, written and checked by the numbers-only
report code; nothing is sent by itself.

### 9.1 The key check (first, before the reader is finished; §11)

The game closed; at most five minutes. Per archive, by our own number: which search found its key, or none; whether the
index opened whole; how many entries it has. Also how long each search took, and whether the trial was cut.

One lead is checked on the way: the index is said to hold a hash of each file's stored bytes. The report says whether
the field is there and whether its shape holds (its size, and its place inside the index), in numbers only. If it
does, the reader can later prove each read by itself, and the match leans less on Smithbox's copy.

**Result, 2026-12-22: passed.** All seven archives opened whole, by search 1, in ten seconds, and every statement about
the index holds, the digest's place and shape among them: 80,193 of the 130,873 files name one (Quarry's log, y1.6).

- **Pass:** every archive present opened. The rest of the reader is then built.
- **Some opened:** I report which searches worked, and we decide on that.
- **None:** the work stops (§5).

It needs `file`, `keys`, `rsa` and the index's part of `archive` only.

### 9.2 The match (S7.11.c)

The owner also points at the folder that Smithbox unpacked in DataPiler's workspace. The run takes each file's place in
that folder as its path, so no path of the game is in the package. It looks up every one of them, then compares the
bytes of an even sample for three minutes. After that it asks for the game to be started, offline as in the earlier
rounds, and repeats a short part. The file that comes back holds counts only: looked up, found, matched, missed, and
the packings met, plus whether Oodle opened a sample to the size its header gives. The README asks whether the
unpacked folder is still there, and the run says so plainly when it is empty.

*As built, 2026-12-22 (`eldennet-engine devkit check`, report kind `devkit_check`):* besides the above it counts, by
fixed words and numbers only: which archive each file was found in, and any found in two; where a file's own size comes
from, for as many files as a minute allows (the index, the packed file's header, or nowhere: Engine's point 3 of K348);
what an entry's digest covers, by trying the stored and the decrypted bytes, each without the salt, before it and after
it; the time that reading, decrypting and unpacking take; and how many binders open. Which folder of the copy stands for
the game's own is found by trying, so the owner may choose any folder near it. While the game runs, only its presence is
looked up, in Windows' list of running programs, by its file's name; the game's process is never opened.

**Result, 2026-12-22: passed whole, on game 2.7.2.0.** All 130,400 files of the unpacked folder were found, and each
of the 130,397 that were compared is the same to the last byte; three were left out, as larger than the run takes. With
the game running, 19,201 more reads gave the same. The player's Oodle opened every one of the 103,279 packed files, and
74,390 binders opened with 613,617 files in them. An entry's digest is SHA-256 over the stored bytes with the index's
salt after them: it held for all 91,521 tried (Quarry's log, y1.15).

- **Pass:** every file compared matches, with the game closed and again while it runs.
- A miss whose size also differs is counted apart: if the game was updated after the unpacking, that is the likely
  cause, and one folder is unpacked again before the reader is blamed.

## 10. The order of the work

1. `keys`, `rsa` and the index, their tests and fuzz targets, then the key check (§9.1). *Done 2026-12-22.*
2. The rest of the reader on invented files (*built 2026-12-22*), then the match (§9.2).
   *Passed 2026-12-22.* That is the first milestone.
3. The map's files and the text (S7.11.d), with the log's own measurements as the checks (WHY§62 to §94): §12.

## 11. What is open

**For the owner:** whether the key check runs first, as a run of its own. *Recommended: yes.* It costs one more short
run, and it tells us whether the reader can work at all before the rest is built.
*Decided 2026-12-22: yes, as recommended.* Owner's words: "Run key check first".

**For Engine**, ruled the same day and written into the sections above: the layering and its casts (§2); keys found
once, an index opened at its first look-up (§3, §5); the exponents and the trial's time (§5); the limits in the game
and the thread that reads (§6). The two report kinds, `devkit_keys` and `devkit_check`, keep their vocabularies in
`devkit/`, and only `en-tools`' lint has to know them.

Whether Smithbox's unpacked copy is still on the owner's PC is asked in the match's README (§9.2). The game has been on
2.7.2.0 in every round since 22 November; no update is known between the unpacking and then, which is not proof.

## 12. The first version: the map's files and the text (S7.11.d)

*Written 2026-12-22, while the match (§9.2) was out with the owner; it has passed since. It stands on the match: the
reader gives back Smithbox's own bytes.*

The map research read these files once, with scratch tools that are gone (WHY§62 to §94). What it measured is in the
log, and those measurements are this step's checks. The layouts themselves are leads until the run (O48).

### 12.1 The parts

| Part | Reads | Gives |
|---|---|---|
| `model` | A map piece's model (FLVER) | For each mesh, its corners' positions, its triangles at the finest detail and its box. Materials, bones, textures and every other part of a corner are skipped, and only their sizes are checked |
| `placement` | A map's placement file (MSB) | The models it names, and each part's type, model, position, rotation, scale and entity number, as they are written. How a turn is applied is the caller's (WHY§92 leaves its direction open) |
| `split binder` | A binder in two files (BHF4 and BDF4), as the tiles have | The same list of inner files as `bnd4`, as places in the second file, so that one tile is read without the others |
| `texture` | A texture pack (TPF) and the images in it (DDS, BMP) | Each image's format, size and levels, and its stored bytes as a view |
| `tile_mask` | The tiles' masks (WHY§73) | For each tile place, whether it is drawn and the pieces that touch it |
| `text` | A text table (FMG) | A number's text as UTF-8, or that it has none |

They are pure readers in `en_devkit`: bytes in, views and numbers out, on the rules of §3, §6 and §7. A path is made from
a map's numbers by a few patterns, one function each. The names of a map's models come from its placement file, so the
devkit still carries no list of paths.

**Left out on purpose:**

- *Decoding pictures.* No one has recorded which formats the tiles use. In the game the graphics card reads the usual
  block formats as they are; the browser needs them decoded. The run counts the formats, and a decoder is written only
  for one that is met.
  *Later (2026-12-22, K372):* true of the graphics card, not of GraceUI, which takes four bytes a pixel and nothing
  else (sides of at most 4,096, 8 MiB a mod). So a block format would need decoding for the game's view as well.
- *The data tables* (the conversion between maps, the keys of the area image). In the game EldenNet reads them from the
  running game already. Reading them from the file needs another key, and no user of the devkit needs that yet.
- *The relief and the floor rule* (WHY§92 to §94). They belong to the map (S7.9.c). The check has only the few sums it
  needs to compare with the log.

### 12.2 Limits, beside §6

A model: 4,096 meshes, 4 million corners and 16 million triangle numbers. A placement file: 100,000 parts and 20,000
models. A texture pack: 4,096 images, each side at most 16,384. A mask file: 1 MiB and 20,000 entries. A text table:
500,000 numbers, a text of at most 64 KiB. A corner's number is checked against the corners there are before it is given
out, and a position that is not a finite number refuses the mesh.

### 12.3 The run

`eldennet-engine devkit map` and `devkit text`, one package, one double-click, no game started and no unpacked copy
needed. The report holds counts and measures only, by words of our own. It is compared here with the log:

| Measure | Expected, from |
|---|---|
| One large square of the base map at three levels of detail: its pieces, how far neighbouring pieces lie apart at their shared edges, the heights' range, and the finest level against the others | WHY§90 |
| One square of the expansion, and one underground map: pieces, how each is placed, characters by type, the heights' range | WHY§92, WHY§93 |
| The far view's pieces for both squares | WHY§92 |
| The tiles: how many a level and a sheet, every subset of a mask there and the rest counted; formats and sizes | WHY§62, WHY§73 |
| The area images: how many, size, how many different values a channel | WHY§80, WHY§82 |
| The text tables of one language: how many numbers, how many without text, by table | WHY§47, en-0046 |
| The talk record's line numbers against the talk tables: found, not found, without text | WHY§1265 |

The numbers behind the last line stay in Lodestar's own report on the owner's PC; the run reads them there and gives
counts back.

*Later (2026-12-22):* the first run has every row but the last, which waits for a later one with Lodestar's finished
record. The run also keeps a log beside its report (O228), and that log comes back too, so it is as safe as a report: a
line of it takes only words written in the source and whole numbers, and a value of any other type does not compile. Of
a fault in the map's files it gives the place and the number that was refused; of one in the text only the place, as
the number may be a letter.

**The first run (2026-12-22, game 2.7.2.0).** The whole check took 1.5 seconds. What the log had measured with the
scratch tools came back:

| Measure | The log | The run |
|---|---|---|
| Base square: pieces at levels 2, 1 and 0 | 32, 10, 4 | 32, 10, 4, each where its number says |
| Its ground: share covered, heights | 93.5%, −52 to 301 m | 93.7%, −52 to 301 m |
| Level 0 against 1 and 2: root mean square, largest | 0.01 and 0.35 m; 0.03 and 0.95 m | 0.010 and 0.344 m; 0.032 and 0.949 m |
| Shared edges: median, 95 in 100 | 0.04 m, 0.19 m | 0 m, 0.009 m |
| Far view: triangles, median, 95 in 100 | 2,807, 0.4 m, 74 m | 2,807, 0.41 m, 81 m |
| Underground map: pieces, at the origin, moved a little, turned | 63, 60, 2, 1 | 63, 60, 2, 1 |
| Tiles at levels 0 and 1; mask entries of the four sheets | 12,442 and 8,078; WHY§73's | the same, every one |
| Every subset of a mask is there | yes | 11,654 of 11,654 |
| Area images, 256 × 256, 24-bit | 48 and 24 files, two each | 47 and 24, two each |

The edges and the far view's largest steps differ a little from the log's; how the scratch tools placed their samples
isn't recorded, so that is the likely cause, not a proved one.

Two things failed, both ours. The expansion's three placement files are of version 74 and the reader took only 73, so
nothing of the expansion's ground was read. And the search for the area images ended at row 15, while the base map's
northernmost square is in row 16. Both are mended, and a second run confirms them.

New: a tile's picture is 256 × 256 with one level, in BC7 (2,844 of the 3,000 opened) or BC1 (156). All 258 text tables
of the six English files opened, 370,189 numbers without a broken one. The file of the second expansion layer holds
every table of the two before it, with the same counts, so it is the one to open: 128 tables.

**The second run (2026-12-22, game 2.7.2.0).** Every file was read, in 1.9 seconds without the scripts. The expansion's
measures came back too, so version 74 of the placement file is laid out as 73 is, in everything this reader uses:

| Measure | The log (WHY§92) | The run |
|---|---|---|
| Expansion square: pieces, assets placed, heights | 50, 4,177, −572 to 463 m | 50, 4,177, −572 to 464 m, each piece where its number says |
| Shared edges: steps over 1 m | 8.6% of the samples | 95 in 100 within 1.41 m, half within 0.006 m |
| Level 0 against 2: root mean square, largest | 0.01 m, 0.18 m | 0.025 m, 0.524 m |
| Far view: median, 95 in 100 | 0.4 m, 296 m | 0.46 m, 296 m |
| Area images, base map: files; different values a channel (WHY§80) | 48; 49, 30, 24 | 48; 49, 30, 24 |

The levels differ a little more than in the log, as the edges did in the first run, and by centimetres.

The event scripts opened as well: 587 of them, by the path that was a lead until now. The check of the spoken lines had
nothing to read, as no report of Lodestar's lay in its folder.
*Later the same day:* answered from the game's memory. The numbers of four lines are in none of its text tables, whose
count agrees with the files' (y1.39), so a line's number is no text's number, and this check has no run to come.

### 12.4 The order

Models and placement files first, then the tiles, masks and area images, then the text: each on invented files, with a
fuzz target each, before the one run for all three.

## 13. The reader's own process for the dashboard (proposal 0014, step 6)

*Agreed by Engine, 2026-12-22 (K437, K440). The program, the messages and their tests are built, and so are the side in
`eldennet.dll` and the first three pages: the self-test, the texts and the map (2026-12-23). What the building changed
is in the text.*

The dashboard's devkit tools read the game off game alone, in a process of their own: a child of the dashboard's
program, started when one of the tools is opened and ended when the last is closed. It parses the game's files, loads the
player's Oodle and holds the archives' keys, and none of that shares a process with the open store and the providers'
keys. The child and the messages are the devkit's; the pages and the side in `eldennet.dll` are EldenNet's.

### 13.1 Which file

**A program of its own, `eldennet-devkit.exe`,** beside `eldennet.dll` (K440). The devkit's commands stay in
`eldennet-engine.exe` for now.

| | A program of its own | A word of `eldennet-engine.exe` |
|---|---|---|
| Size | 1.0 MB | 13.9 MB |
| What is in the process | The reader and the messages | Also the store, the model client and its network code, the key trial and every developer command |
| In the player's package | One small file more | DESIGN's list of the install folder doesn't have it today |

So a build rule, not care, keeps the network and the store out of the process that parses the game: it may link
`en_devkit`, `en_proto`, `en_gal`'s offline part and the messages' library, and nothing else. The build also stops when
the program imports anything but Windows' plain libraries, a network library among them. It is a program without a
console, which would be a second process beside it (`conhost.exe`), and the job below allows one.

### 13.2 How it starts and ends

What `eldennet.dll` does:

- It starts the file by its full path with two anonymous pipes as its standard input and output. The child inherits those
  two handles and no other.
- **The command line holds nothing:** the game's path goes through the pipe, so no list of running programs shows it.
- **The environment is a new one** with what Windows itself needs (`SystemRoot`) alone. A provider's key may stand in an
  environment variable, and the child must not be given it.
- A job object holds it: ended with its last handle, no process of its own, 1 GiB of memory at most.
- It never does any of this in the game, only in Developer mode, and only once the player has agreed to the disclosure.

What the child does:

- One thread reads the messages and another answers them, one at a time and in the order they came. At most 16 may be
  without their answer, `open` counted; one more breaks the rules, since a child that stopped reading would not notice
  that its input closed.
- **When its input closes, it ends at once,** in the middle of a file too: it has nothing to save. That holds without the
  job as well, so nothing is left running after a crash of the dashboard's program. A write of no bytes counts as
  closing: some systems tell of a closed pipe in the same way (Wine does).
- Before it reads the first message it lowers its own rights (Windows' low integrity level), so that Windows itself
  refuses it every write to the player's files. Then it asks Windows whether that holds, and `ready` passes the answer on.
  *A lead: whether Oodle and the archives still open then is for the owner's PC to show; if not, this falls away.*
- It turns Windows' error reports off for itself, since a crash dump would hold keys and the game's data: a crash ends it
  before Windows hears of it. For the few kinds that no program sees coming, such as a damaged heap, it asks Windows to
  leave the memory out of the report. It writes no file and no log.
- Its exit codes: 0 its input closed, or nobody reads its answers; 1 the game could not be opened, which it has said;
  2 started without the pipes; 3 a message broke the rules of §13.3, another version of the messages among them; 4 it
  crashed.

If it dies or doesn't answer in time (30 s for `open`, 10 s for the rest), the page says that the devkit's tool has
stopped and offers to start it again. Nothing starts it again by itself.

How `eldennet.dll` runs it, as built:

- Its main thread does it all on its wakes, ten a second at least: it looks whether an answer lies in the pipe and never waits
  for one. A question that the pipe has no room for is refused, not waited with. No thread was added.
- It learns the game's path from the program that loads it, `eldennet-dashboard.exe`, which has it from its own
  settings: a new last field `game` of the block they share (`en/proto/offgame.hpp`, now version 2). The path is
  never logged.
- The child runs while three things hold: Developer views are on, the player has agreed, and a page of the tools is open
  in some tab. When the last one closes it is ended five seconds later, so that going from one tool to the next does not
  open the game anew; when the player takes the agreement back or turns Developer views off, at once.
- If the job's limits can't be set, it does not start.
- "Check my game" (on Tools › Devkit) and "Open my game again" (on the two viewers) end it and start another, so that
  a game updated meanwhile is read as it now is. While the game is being opened or checked, the button does nothing.
- Each page asks only its own questions: the self-test runs while Tools › Devkit is open, and the two lists of tables
  are read once, when Game texts first is. One text is asked for at a time. Of several asked for while one is being
  read, the last is looked up next and the others are dropped.
- Which maps there are is asked once, when Game map first is open. A tile is asked for as soon as a view wants it, up to
  twelve at a time, which leaves room among the sixteen for the other questions. GraceUI has at most eight in hand. Every
  tile GraceUI asks for is answered once: with none when the reader has ended meanwhile, or could not read it.
- EldenNet's log has a line for its start, for each question's word, time and fault, and for its end with the exit
  code. The tiles are told together, at most one line in half a minute: how many, the slowest and how many failed.
  Nothing else of it is logged.

### 13.3 A message

Two lengths of four bytes, low byte first, then the **head** and the **body** of those lengths.

- **The head** is one JSON object, at most 16 KiB. It holds words of ours, whole numbers and booleans, and nothing else.
  It is written in one way only: the fields in the order of the alphabet, without a space.
- **The body** is bytes, often none: at most 128 KiB to the child, 1 MiB from it. All that is the player's or the game's
  goes there: the path, a text, a picture.

A body goes to the page that asked and nowhere else. A head isn't logged either, as those of `tables` and `text` hold the
game's own numbers: EldenNet's log has the question's word, the time it took and the fault's word (K440). Each side checks
the lengths before it asks for memory, and takes an unknown word, a missing or a second field, a head written in another
way or a number outside its range as a broken rule: the child ends with 3, and `eldennet.dll` ends the child.

### 13.4 The questions

The word of a message is its field `t`. Every question but `open` has an `id` of the asker's, from 1 on. It gets one answer
with that `id`: its own word again, or `fault`, whose `why` is one of §7's words, or `failed` for a fault of the child's own.

| To the child | Fields | The answer |
|---|---|---|
| `open` | `v`: the messages' version, 2 since §18.8. Body: the full path of the game's executable | `ready`, with `v`, the build's `label`, the version of the `game` (four numbers, or none), the `archives` found and those `usable`, `oodle` (`ok` or a fault's word), and `lowered`: whether the child's rights are lowered. It comes first and once; after a `fault`, which has the `id` 0, the child ends |
| `check` | | The install's self-test, its files read anew. `parts`: for each kind of file the tools need, `ok` or a fault's word: `masks`, `tiles` (their list), `tile`, `items` and `menus` (the two text binders), `placement`, `model`. `millis`: how long it took (K440) |
| `maps` | | `base`, `under` and `expansion`: how many places of the finest level have a tile; 0 for a map that isn't there |
| `tile` | `map` (one of those words), `level` (0 to 2), `column` and `row`, from the top left, below 41, 31 or 9 by the level | `seen`: how many of its pixels are map. Body: 256 by 256 pixels, four bytes each, rows top first; none when `seen` is 0, as where the map has no tile |
| `tables` | `binder` (`items` or `menus`) | `tables`: for each its number, and how many numbers and texts it holds. `refused`: files in the binder that are no table the reader knows |
| `text` | `binder`, `table`, `number` | `has`: `text`, `no_text` (the table has the number, without a text) or `no_number`; `before` and `after`: the nearest numbers with a text, or none. Body: the text as UTF-8. A table there is none of is a `fault` |

- **A tile** is the one the game draws there with every piece of the map found (WHY§73), cut to the map (O231). Its
  format is the one GraceUI's map block takes, so `eldennet.dll` hands the body on as it is. The three levels are the
  game's own, at 1, 0.74857 and 0.19875 of the finest (WHY§76), which GraceUI's maps allow (WHY§734).
- **A text** is looked for in the newest layer the player has, which holds the older ones' tables too. English at first.
- `before` and `after` let the page step through a table without a list of it: one text at a time, and none in advance.
  They pass over the numbers without a text: in the talk table those are 51,300 of 59,587 (y1.39).
- **§18.8 has three questions more,** for the icons.
- **There is no question that takes a path or names a file,** none that answers with more than one text or picture, and
  none for the keys.
- Later pieces add questions of their own and raise `v`: a content plugin's ids (1.1), pictures, models. The two sides
  come in one package, so another `v` or `label` than its own makes `eldennet.dll` refuse the child.

**Time and memory.** On the owner's PC, opening the install takes 0.1 s, the text tables 0.05 s and the 3,000 tiles of
the map's check under 1.5 s, so a tile is far inside GraceUI's 10 s. A file may have 64 MiB, packed and unpacked, and one
is read at a time; the tiles' list and the last text binder stay in memory while it runs. The job's 1 GiB is the bound of
the whole.

### 13.5 One library for both sides

`en_dk_messages` (`devkit/messages`): the frame, the heads and their checks, written and read, over `en_proto` and the JSON
library alone. The child links it, and so may `eldennet.dll` (K440): it holds not a line of the reader. With one text of the
rules the two sides can't part. The build holds the rest: `en_dk_messages` links those two alone, and the configuration
stops if `eldennet.dll` ever links another target of the devkit's (`en_link_never`).

### 13.6 Tests, with no game file

- The heads: every word, every bound, every field left out or given twice. A fuzz target for both directions
  (`dk_messages`), which also writes each message it took and compares the bytes.
- The child whole, on the invented game the devkit's tests make, driven through its pipes on Linux and under Wine by
  messages written a second time in Python (`child_test.py`): each question; many messages in one write and one message in
  many; lengths too large; nonsense; far more questions than may wait.
- It is gone within a second when its input closes while it works, when nobody reads its answers any more, and (on Linux)
  when the process that started it is killed. It wrote no file, and it printed nothing.
- No word of a text, no path and no name in any head, as `cli_test.py` looks for them in the commands' reports.
- The side in `eldennet.dll`, without Windows: `test_devkit.cpp` plays the child's part by hand, late answers, answers
  nobody asked for and another version's among them.
- That side with real processes, under Wine (`launcher-devkit-reader`): what the child is given, its end with whoever started
  it, and the child itself on the invented games. **Wine takes a job's limits and doesn't keep to them,** so one process
  and 1 GiB are asked for here but seen to hold on Windows alone.
- The page through the DLL with no game (`launcher-eldennet-devkit-page`), over a GraceUI of the tests' own.
- One short run on the owner's PC, with the first tool: does it start with its lowered rights, and read; does the job hold.

### 13.7 For the player

**Tools › Devkit** (`tools.devkit`), in the browser with the game closed, with Developer views on. Its header has the
switch "I agree to Safe use" and the button "Check my game". The disclosure of proposal 0002 §2.4 stands on the page word
for word, before the agreement and after it. The agreement holds while the dashboard runs and is asked for again at
the next start: it is kept in no file. Nothing of the game is read before it.

The self-test shows the devkit's version, whether the game's archives open, whether its unpacker (Oodle) was found, and a
line for each kind of file: "Read.", or what is wrong with it in words.

**Tools › Game texts** (`tools.texts`), the first viewer, with the same switch: one agreement holds for all the tools. It
lists the text tables of both files by the game's own numbers, with how many numbers and texts each holds. "Open" shows a
table's first text; a number typed is looked up in the table that is open; "Previous" and "Next" go to the nearest number
with a text. The page says when a number is there without a text, when its text is empty and when it isn't there. Of a
text, the first 16 KiB are shown, and the page says so when there is more. There is no search for words and no list of
texts: either would hand over many at once.

A shown text is in the memory of the reader, of `eldennet.dll` and of the browser's page, and goes with the reader. The
log has "text", the time and "ok": no table, no number and no word.

**Tools › Game map** (`tools.map`), the second viewer, with the same switch, has a tab for each of the game's three maps:
"Above ground", "Below ground" and "The expansion", in our own words. Each is GraceUI's map block, with every map
fragment found, no heights, and nothing marked on it. A view asks for the tiles it shows, the coarsest first, so there is
a rough map and then a sharp one. The page also says how many pictures each map has, and when a piece of it could not be
read.

GraceUI keeps the tiles it was given in the memory of the process that serves them, 32 MiB at most, and the page those it
draws; neither writes one to a file, and they are sent with `Cache-Control: no-store` (Grace, 2026-12-23). They go when
the map gets a new revision, a number that only goes up: `eldennet.dll` publishes one when the maps are there, and one
more when the reader ends, the agreement is taken back or Developer views are turned off, also when no page is open any
more. What Windows itself pages out of a program's memory is outside this.

The disclosure on the three pages and in `devkit/README.md` has O78's line, as two sentences: the viewers are for looking at
your own copy, and using them to pass the game's assets on, as images, captures or copies, is among what we condemn. The
commands show nothing of the game, and their disclosure stays as it was.

On the map's page and the texts' page, beside the disclosure (O75):

> This page shows all that your game holds, places and words you haven't met yet among them.

## 14. How high the ground lies (S7.9.c, the file half)

*Built 2026-12-23, and run three times on the owner's files the same day (§14.7). Its rules are the log's (WHY§90 to §94,
y1.43, y1.45, y1.46), and the tiles' form is GraceUI's (WHY§734). What was built since the third run is LIKELY until the
next: the marks, the filled gaps and the sea's ends (§14.2).*

EldenNet's map is shown in relief when GraceUI gets a tile of heights for a tile of the picture. The files hold no such
tile: the ground is models. The reader lays a grid over them and takes the topmost surface under each point.

### 14.1 What it gives

| Part | Gives |
|---|---|
| `heights` | A sheet's grid of samples: 2,625 each way, 4 m apart, in the sheet's own frame (§14.8), so sample 64 of a tile lies under pixel 256 of its picture. A tile is 65 × 65 of them in decimetres, `int16`, the rows from the north, the edges shared with its neighbours. Every sample has a height once the ground is evened out (§14.2); before that, −32,767 where nothing was read |
| `land` | The ground under sheet 0 or 10 as such a grid, and whose ground each sample is |
| `caves` | The floor of one map outside the open world, in cells of 2 m of its own frame; and such maps put on a sheet |

The levels are heights' own, as GraceUI takes them: a tile of level 1 covers 2 × 2 of level 0's, one of level 2 covers
4 × 4. They are not the picture's levels, whose scales are 0.74857 and 0.19875. A coarser sample is the mean of the
ground round it, the nearer the heavier, so two tiles agree along their edge at every level.

### 14.2 The open world

- **The 1 km squares' own models** (`_02`), each where its square's placement file puts it: centimetres from the finest
  level (WHY§90, WHY§92), at a small part of its size.
- **The far view** (`_00_00_99`) only where the squares have nothing. Its models of the kind 90 are used alone, one for each
  square, placed by the numbers in its name. It is coarse: 74 m and 296 m off at the 95th percentile at cliffs.
- **Counted by tile** (Engine, K452): how many of a tile's samples come from the squares, from afar, and from nowhere. So
  a tile that is only coarse can be told from one that is exact, and shown or left out by that.
- A sample up to 5 cm beside a triangle counts as under it, so that no crack shows between two models.
- **Squares of sea that nobody sees go** (`drop_slabs`). The game lays its sea out square by square, also far below a
  mountain and behind the tree that is painted on the expansion's map. In a relief each is a pit or a slab with straight
  sides. A level piece of at least half a tile goes when no ground touches it; one under eight tiles goes as well when
  more than half of its border runs along the tiles' own edges and meets no ground within a step of 2.9 m. On the
  pictures of the first run that takes the eight squares of the base map and the two pieces of the expansion that the eye
  picks out, and leaves every lake and the open sea.
- **Specks go too.** A square that is all sea has a model of some metres in the middle or at the corner of a tile, which
  is no land. Models of the squares under 32 m across are left out and counted. So is each piece of the squares' ground of
  under 128 samples that touches no other and reaches within 16 m of a tile's middle (`drop_marks`): marks of up to 60 m
  that the third run still showed.
- **Every gap is filled** (`even_out`; Engine, K466). GraceUI fills a gap only inside a tile and from what that tile knows,
  so a gap over several tiles would be a hole with straight edges. The reader fills it before the tiles are cut, over the
  whole sheet: a sample that isn't known takes the mean of its neighbours, as a stretched skin does. It is found on grids
  each twice as fine as the last, so a gap of kilometres takes no longer than a crack. Ground that was read stays as it is.
- **The sea's straight ends slope.** Where the sea stops along a tile's edge for at least half of it, at nothing or at
  another height, the light would show a wall as straight as a ruler: the step between the two planes of open sea, and the
  bay south of the snow. From such an end inwards the sea gives way over a kilometre, ever less, and leads over to what
  lies beyond. Only level pieces of half a tile or more count as sea; a shore that is no tile's edge stays a shore.
- **What was read is still told from what was filled:** the counts by tile, and for every sample whose ground was read
  there. What lies outside the drawn map is for EldenNet to leave out (−32,768, O231).
- **Left out and counted:** a model that can't be read, and one that is turned; of the 1,273 pieces of both open worlds
  none is.

### 14.3 The caves

WHY§94's rule: of every floor no steeper than 50°, in cells of 2 m, those joined by steps of at most 2.9 m to a floor that
a character stands on; and of these the topmost in each cell. Models wider than 1,024 m are the rock or
the water round everything and are left out, as are the kinds 90 and 91. The bound was 4 km until the first run, where a
level plane some 3 km long passed for a floor of `m12_02`, and 2 km until the second, where a square of land 1,169 m wide
passed for one of `m16_00`. Of twelve maps whose widths are known, ten have no piece wider than 657 m; the other two are
`m16_00` and `m22_00`, with one of 1,380 m. The answer says how wide the widest model taken is, and the narrowest left out.

- **Which way a floor faces is found, not assumed.** The two sides of a surface differ in the way its corners go round. The
  reader gathers both, and takes for a floor the way that most characters stand on. The answer says how many stand on the
  one and on the other. All eight caves gave the same way, against the clock seen from above, and so did the five castles
  with enough people on their floors. Where nobody tells, that way holds.
- **A turn goes with the clock,** seen from above: x' = x·cos + z·sin and z' = z·cos − x·sin. Many pieces of the castles
  are turned about the vertical, 77 of the 315 of `m10_00`. The third run asked the characters of six maps, and 183 of 188
  stood on the floors that this way gives (y1.46). A piece turned in any other way is left out and counted; none was met.
- **The seeds** are the map's own characters, from its placement file. The caller may add places it knows: the resting
  places, whose rows are game data that the devkit doesn't read.
- **Where a cave lies under the world** is the caller's to say as well. EldenNet reads the rows of
  `WorldMapLegacyConvParam` from the game (WHY§78) and hands over the place of the map's origin; the reader reads no
  data table (§12.1).
- **Several maps on one sheet** (`put_maps`): where two have a floor, and where the open world has ground as well, the
  highest shows. Sheet 1 has no ground but its caves'. The castles are such maps too, and the open world's squares have
  holes where they stand. A map that can't be read keeps none of the others away.

### 14.4 What stays EldenNet's

The pieces that a player hasn't found (−32,768), a sheet's revision, the cache of tiles, and which cave belongs to which
piece of sheet 1. The reader knows nothing of a player.

### 14.5 In the game too, from the reader's own process

`eldennet.dll` links nothing of the devkit but its messages (§13.1). So the heights that the map needs in the game come from
the reader's process, as the tiles do, and EldenNet keeps them in its cache. The questions for them join §13.4's with the
Map page (S17.1.d); until then only DataPiler's library asks (`en_dk_heights`, `en_dk_cave_floor`; its interface's number
is 8).

### 14.6 What it costs beside the game

| | |
|---|---|
| A tile, handed over | 8,450 bytes |
| A sheet's grid while it is read | 13.8 MB, and as much again for the far view |
| Evening it out | under a second here, and some 120 MB more while it lasts |
| A model, unpacked | one at a time, some MB |
| A tile out of a grid that is held | microseconds: 4,225 samples are copied; at level 2, up to 49 means each |
| A sheet's whole ground, read (the owner's PC) | base map 1.3 s and at most 63 MB in the process, expansion 1.1 s and 84 MB |
| A cave's floor, read (the same) | 0 to 0.7 s, at most 78 MB |

One tile can't be read by itself much more cheaply than its square: a square's models have to be opened first. So the
reader's process reads a sheet once and cuts its 1,681 tiles from the grid, and EldenNet's cache holds them from then on:
14.2 MB for a sheet at level 0. `stop` is asked before every model, so a reading can be given up within a moment.

### 14.7 Tests, and the run

- **Without a game:** invented worlds and halls of stairs, bridges, stacked floors and rock, whose heights are worked out by
  hand; the grid against a plain calculation of the test's own; every sample at every level against its tiles; a fuzz target
  over all of it (`dk_heights`); the library's calls from C++ and from Python, on files that Python writes by itself.
- **On the owner's PC,** one job of DataPiler (0.2.52, en-0057), nothing started by hand:

| Question | What answers it |
|---|---|
| Does the ground lie under the map? | One picture: the game's own map lit by the ground read. A shift of a pixel, 8 m, would show at every shore and cliff |
| Is it the right height? | The game's own characters: how many stand within 2 m of it, apart for tiles whose ground is all the squares' own |
| How much is coarse, how much is missing? | The counts by tile, and a picture coloured by them |
| Which way do a floor's corners go? | The characters of eight maps, each asked by itself |
| Does the rule still pick 85.9% of the characters' floors? | The same six maps as WHY§94 |
| What does it cost? | Seconds and the most memory held, for each sheet and each cave |

The pictures stay on the owner's PC unless they send them by hand (DataPiler's DP30). The log holds counts.

What it gave (game 2.7.2.0, 11 seconds for the whole job):

| Question | Answer |
|---|---|
| Does the ground lie under the map? | It does once the map is moved: the formula in use was about 175 m off (§14.8) |
| Is it the right height? | Of the base map's 10,832 characters 73% stand within 2 m of it, 22% higher (on what is built on the ground), 3% lower, and 3% have none under them. On the expansion 66%, 21%, 11% and 2% of 6,205 |
| How much is coarse, how much is missing? | Base map: 394 tiles of the squares' ground alone, 187 of both, 5 of the far view's alone, 1,095 of none, most of them outside the map. Expansion: 90, 148, 44 and 1,399 |
| Which way do a floor's corners go? | Against the clock, on all eight |
| Does the rule still pick the same floors? | Of the characters that stand on a floor, their own is the one shown for 89% over the eight maps, 2,134 of 2,402 (WHY§94: 85.9% over six). `m12_03` alone: 250 of 357 stand on one, as WHY§93 counted by another way |
| What does it cost? | §14.6 |

What the pictures showed that no count had: the squares of sea and the plane in `m12_02`, mended since (§14.2, §14.3), and
land that the map draws and the game has no ground for. That is mostly the mountains in the north, which nobody reaches,
and the places of the castles.

**The second run** (DataPiler 0.2.55, en-0058; 18 seconds): the same two sheets as they were then; sheet 1 with its caves
under the map of the underground, which tests the conversion and the frame at once; and both open worlds with the castles on
them.

| Question | Answer |
|---|---|
| Does each map lie on its ground now? | Yes, within a pixel of 8 m. Base map: 0 m across and 5 m down, over 29 windows a median of 0 and 3. Expansion: 1 m and 5 m, over 11 windows 1 and 5. The underground, measured by how much lighter the drawn halls are than the rock round them: all caves together agree best where they lie; of five places taken apart four agree within 20 m, and the fifth, drawn pale round a dark floor, misleads the measure and fits by eye |
| Do the conversion rows put the caves right? | Six of the eight maps lie on their drawings. `m12_08` and `m12_09` have no row that leads to the sheet and are missing |
| Are the squares of sea gone? | Yes: seven pieces on the base map, two on the expansion's, and the plane in `m12_02`. Left were specks of some metres and the land round `m16_00`, mended since (§14.2, §14.3) |
| Have the castles a floor? | Five have: `m10_00`, `m11_00`, `m14_00`, `m16_00` and `m22_00`, with 82%, 35%, 87%, 88% and 44% of their characters on it. `m18_00`, `m20_00`, `m20_01`, `m21_00`, `m21_01` and `m28_00` have next to none: at most six pieces each, ten of the sixteen turned. LIKELY they are built of the assets that the placement file puts, which the reader doesn't read |
| Which are left out? | `m13_00`, `m15_00` and `m25_00`: their rows put parts of them in places 0.9 to 3.7 km from each other. `m10_01` has no row |
| What does it cost? | Base map with its castles 3.6 s and 85 MB, expansion 1.3 s and 94 MB, underground 1.1 s and 88 MB |

**The third run** (DataPiler 0.2.56, en-0059; 12 seconds): the floors of ten castles and four caves with their turned
pieces, and both open worlds without the specks.

| Question | Answer |
|---|---|
| Which way does a turn go? | With the clock: 10 characters to 2 in `m10_00`, 3 to 2 in `m11_00`, 61 to 0 in `m21_00`, 108 to 0 in `m21_01`, 1 to 0 in `m12_03`, and 0 to 1 in `m28_00`, whose one turned piece has 15 cells of floor |
| Have the castles their floors? | Seven of the ten, whole and without holes to the eye. Of their characters stand on one: `m10_00` 379 of 433, `m11_00` 194 of 541, `m14_00` 406 of 453, `m16_00` 244 of 286, `m21_00` 62 of 206, `m21_01` 110 of 236, `m22_00` 143 of 285. `m21_00` and `m21_01` have theirs from turned pieces, which the second run left out. `m18_00`, `m20_00` and `m28_00` have one or two pieces and next to nobody on them |
| Does the bound of 1,024 m cost a cave its floor? | No. The widest models taken are 891 to 948 m, and as many characters stand on a floor as before |
| Are the specks gone? | On the expansion yes: 122 models left out, and with them a further square of sea of some 1.5 km², which only they had touched. The base map had about ten marks left, mended since (§14.2) |
| What stays? | One square of low ground beside the eastern mountains, as large as a tile. It slopes gently and is the game's own, so it stays |

**The fourth run** (DataPiler 0.2.57, en-0062; 7 seconds): both open worlds, finished.

| Question | Answer |
|---|---|
| Has every sample a height? | Yes: 5.0 million of the base map's were filled in from what lies round them and 6.4 million of the expansion's, most of them outside the drawn map |
| Do the gaps show? | Not as holes, pits or lines: the fill leads over from one coast to the other |
| Are the marks at the tiles' middles gone? | Yes, all ten of the base map |
| Has the sea straight ends? | None to the eye. On the base map 629,670 samples slope towards one, on the expansion none |
| What stays? | In the mountains of the north and the north-east the game's own ground ends along tiles' edges, high above what lies beyond. The slope from there is even, but the edge itself is straight |
| What does it cost? | 1.9 s and 161 MB for the base map, 1.6 s and 158 MB for the expansion |

### 14.8 Where a sheet lies in the world

Map x = X − 7,040 and map y = 16,512 − Z, in metres, on the sheets 0, 1 and 10 alike. WHY§78's numbers were 1 m and 176 m
off on the base map, and 80 m and 172 m on the expansion's. How that was found is y1.43's. The second run measured it on
all three (§14.7).

These are edges of the world's own tiles of 256 m, which are centred on their numbers: 27.5 and 64.5 times 256. So a tile
of the sheet's level 0 is one tile of the world, column c and row r counted from the north-west being the world's 28 + c
by 64 − r. The library says where a sheet lies along with its heights, so that no caller keeps the numbers.

## 15. The great fights in the event scripts

*Built 2026-12-23, after the owner allowed it (DataPiler DP43, "Allow event scripts"; Engine's K496), and run on the owner's
files the same day. What is said here of the game's steps came from ER08 §4.1 and other projects' notes; §15.5 says what the
files bore out.*

### 15.1 What it takes, and what it leaves

From a script it takes numbers of two kinds, and hands over nothing else that a script does:

| Row | Its numbers |
|---|---|
| A bar | the event that shows it, the character it is shown for, the number of the name on it |
| A fall | the event that settles the character's death, the character, and each flag that this event sets, with whether that comes after the settling step |

A bar and the fall that belongs to it mostly stand in two events, so they are tied by the map and the character's number.

### 15.2 The form

`script.hpp` reads the file (`EVD`, the form with places of 64 bits). It is events, each with its steps, a step being a
bank, a kind and its numbers as bytes. An event that others start has a list of what is put where: so many bytes of the
numbers it is handed, over so many of a step's own. A file of another form is refused, and the header's sixteen numbers
are handed over, so that a run shows how it differs. `amiss` counts the places where one thing doesn't begin where the
last one ended, as `placement` does it: 0 bears the form out.

Every place and count is held against the file. No two events may share a step, and what a file can make its reader do
has an end, however its events start each other.

### 15.3 The fights

`fights.hpp` goes through each event as it is started, with the numbers it is handed in their places, down to eight starts
deep. Without that most bars would have the number 0, since they stand in events that others start. An event of the file
that every map shares (`common_func`) counts for the map that starts it. One of the map's own that nobody in the file starts
is the game's to start, and is gone through as it stands.

| Step | Read as | Held to be right when |
|---|---|---|
| 2003:11 | a bar: shown or not, character, place among the bars, name | at least half of the name numbers are among the game's names, and the characters stand on that map |
| 2003:12, 2003:15 | a great foe's death, a lesser one's | the characters with a bar fall in the same script |
| 2003:2, 66, 69 | a flag that is set | many of the flags have the fallen character's own number, as the game does for its great foes |
| 2000:0, 2000:6 | the start of an event of the file's own, of a shared one | next to no start is of an event that isn't there |

Which steps set a flag is the weakest lead. So the reader hands over any act on three numbers that looks like one, with its
kind, and DataPiler keeps a kind that isn't in the table only when it sets a flag with the fallen character's own number.

### 15.4 The library and the run

Interface 9 has `en_dk_fights(map, take)`, and `EN_DK_NO_MAP` for the script that belongs to no map. It counts events gone
through, starts of nothing, steps that want more numbers than they were handed, and the like, so that the log of a run
tells whether the scripts were understood. DataPiler 0.2.59 asks for every number a map can have (S118); en-0067 is the job.
The share file is for research. What EldenNet commits from it is the numbers it uses, each marked as read in the script
until play confirms it.

### 15.5 The run (DataPiler 0.2.60, en-0067; game 2.7.2.0; 46 seconds)

| Question | Answer |
|---|---|
| Is the form right? | Yes: 586 scripts read and none refused, 4,641 events with 99,795 steps, all of the file version 205, and nothing out of turn in any, the shared one included |
| Are events gone through as they are started? | Yes: 17,762 runs. 60 starts name an event that isn't there, and 296 steps want more numbers than they were handed, about 1 in 300 runs and 1 in 60 |
| Are the bars bars? | Yes: 270 with 243 names, and 242 of these are the game's names. Of the 260 characters 246 stand on the script's map, 8 on another and 6 on none |
| Are the falls falls? | Yes: 228 characters fall, each with a flag, 213 of them with one of their own number. 220 of them are among those with a bar |
| Which steps set the flags? | 2003:66 (480) and 2003:69 (29), and no other kind that looked like one |
| Does it agree with what was known? | With all 21 of the boss flags in ER05 §7 and ER07 §3, which came from lists on the web, and with all twelve `boss.` flags of the catalogue, each set by the fall of the foe whose name is on the bar |
| What stays open? | Whether a flag is set in play when the script says so. The first fight the owner wins with the flags' watcher on will tell |

### 15.6 Where a script sets a flag (DP44)

EldenNet reads flags to know what has happened. A fall's rows show what is set as a foe falls; what else sets a flag, or takes it
back, they don't. `find_flag_places` answers that for the flags its caller names, and for no other.

- **How events are gone through** is as in 15.3, and is one piece of code now (`event_walk.hpp`) that both use: each event once
  for each start, with the numbers it was handed in their places, and the shared script's events for the map that starts them.
- **What counts as a place:** a step on one flag (2003:2, 66, 69) and, as a lead from other projects' notes alone, a step on a
  range of flags (2003:22, 63) or on one of a range at random (2003:17), when a flag asked about lies in the range. Every place
  is handed over with its kind. The caller believes the ranges' kinds only while nearly all of their steps are laid out as two
  numbers, the lower one first, and an on or off.
- **What is handed over:** the flag, the event's number, set or taken back, one flag or a range, and the kind. A place is told
  once for each event, however often the event is started.
- **An event's own number** may be a flag too: other projects' notes say that the game sets some events' numbers when they end.
  The reader counts the events whose number is asked about and says nothing more of them.
- **What it can't see:** a flag set by the game's own program or by a character's talk script. "No script sets it" is therefore a
  reason to look closer, never a proof that nothing does.
- **The library** hands it over with `en_dk_flags` (interface 10; the range's two ends since 11, §15.9), at most 1,024 flags a call; DataPiler asks for at most 200 a
  job (`read_flags`, its S119).

en-0070 asks for 179 flags: the 62 of the catalogue that have a number, the 35 that Lore's text rests on, and the 130 that a
great foe's fall sets (leads/great-fights.json); some are in two of the lists.

### 15.7 The run (DataPiler 0.2.61, en-0070; game 2.7.2.0; 44 seconds)

| Question | Answer |
|---|---|
| Were the scripts understood? | Yes: the same 586 scripts, 4,641 events and 17,762 runs as in 15.5, none refused and nothing out of turn. 23,619 steps act on one flag and 1,213 on a range, and not one range is laid out otherwise than two numbers and an on or off |
| Which steps gave the places? | 2003:66 (198), 2003:69 (38) and the range 2003:63 (27). 2003:2, 2003:22 and 2003:17 gave none for these flags |
| How many of the 179 are set by a script? | 172, of them 14 by more than one event or on more than one map. 30 are taken back somewhere |
| Which does no script set? | 104, 134, 136, 137, 138, 140 and 3186, all seven the catalogue's. 3186 is taken back all the same |
| What does it say of the great foes? | Every flag of their falls is set by a script. Two of them, 9021 and 9295, stand for many foes and are taken back, so neither tells who fell |
| What stays open? | Who sets the seven. The game's own program and the characters' talk scripts aren't read |

### 15.8 One update for DataPiler and the reader (DataPiler 0.2.62, DP45)

On 2026-12-23 the owner asked for one package in place of two: "if the devkit needs updating it will just do it along the
datapiler update. From now on that is." So `build.py library` still makes the reader's package, and DataPiler's release takes it
in, as `reader/EldenNet-Devkit-Library`:

- The package's README states the interface (`EN_DK_ABI`) since devkit.15. DataPiler's `tools/reader.py` refuses a package that
  isn't whole by its own `SHA256SUMS`, or whose interface isn't the one that this DataPiler knows.
- The files are the release's own: listed in its manifest, compared at each start, backed up and put back with the rest. DataPiler
  and the reader can no longer get out of step.
- The repository never holds the package. DataPiler's `tools/release.sh` puts it in when an update is made.
- An update that DataPiler's workflow would make on GitHub has no reader to take yet, so the workflow stops. Whether a public release
  holds the reader, and how it gets it, is DataPiler's DP46 (open): DP39 keeps the library out of EldenNet's package for players.

A change of the reader now always goes out as a DataPiler update, with a new version of DataPiler. The devkit's own commands
(`devkit check`, `map`, `text`) stay a package of their own, for EldenNet alone.

### 15.9 The range a flag is taken back with, and items by their flags (devkit.16, DataPiler 0.2.63, DP47 and DP48)

EldenNet's quest steps rest on leads for 49 flags (Lore's B59). Two questions about them were left: which steps can no longer be
read once a later one takes a whole range back, and which item each flag of an item belongs to. On 2026-12-23 the owner allowed
both checks.

- **The range (interface 11).** `en_dk_flag` has two more numbers, `first` and `last`: the range that the step takes, or the flag
  itself, twice, for a step that takes it alone. They are the only numbers of flags that nobody asked about, and they come only
  with a range that holds one that was. Two ranges in one event are two places.
- **The items need no change of the reader.** DataPiler's `check_items` reads the game's item lots through Smithbox and answers
  for the flags, or the items' numbers, that a job names: the lot's row, the item's number and kind, and whether its name holds
  the job's own words.
- **Two jobs,** so that one can't cost the other its result: en-0071 looks for the 49 flags in the event scripts, and en-0072
  asks about the 38 flags of Lore's rows and about 20 item numbers, one of them LIKELY the medallion's.

### 15.10 The run, and an item found by its name's words (DataPiler 0.2.63 and 0.2.64, DP49)

en-0071 took 47 seconds and en-0072 took 46 (game 2.7.2.0). The scripts were understood as in 15.7. Nine of the 21 item numbers
hold and twelve don't. All 24 stage numbers are taken back as a whole range by the event of their block. The log's y1.62 has the
tables.

For the items that are still missing nobody has a number, and 20 more steps wait for one. On 2026-12-23 the owner allowed a
question of words alone (DP49): DataPiler tells the lots of the items whose names hold them, or none when more than four items do.
The reader doesn't change for it. en-0073 asks for the items in the lots that are handed over or picked up, and first about eight
flags that are leads; en-0074 asks for them among what is dropped.

### 15.11 Which flags an event asks before it switches a character (devkit.17, DataPiler 0.2.65, DP50)

96 of the quest stages have no flag of their own, and for many of them what tells is whether a character stands somewhere. Which
flags decide that stands in the event scripts. On 2026-12-24 the owner allowed DataPiler to ask for it, within bounds: only for
characters that EldenNet binds to one of its own, 500 at most, one row for each step, eight flags at most, numbers only.

- **Whose body it is** comes from the maps: `en_dk_bodies` gives the bodies that a map holds for the rows of the table of
  characters that a caller names, each with its own number and the up to eight groups it belongs to. A script can switch a group too.
- **Which steps count:** `en_dk_switches` takes those numbers and gives the steps that switch one of them on or off (2004:5), each
  with its event, what the event has waited for before (nothing, time alone, something else), and the flags it has asked.
- **An event is followed as a flow** (`event_flow.hpp`). A step may end the event, leave out the next ones or go to a label, by one
  flag, by a range of flags, by a group of conditions, or by something that isn't a flag. The reader keeps the ways that lead to
  each step, with the flags that each way needs set and those it needs clear. A flag that was asked before a wait may be otherwise
  after it; then the later answer counts.
- **What a flag has to be** can differ between the ways, so the answer doesn't put them into one word (Engine's K567): it gives how
  many ways there are, and for each flag on which of them it has to be set and on which clear. A flag that is on neither list was
  asked, but the step is reached either way.
- **Where it claims nothing:** past 16 ways, or 12 flags on one of them, it says so and gives the flags alone. When an event asks for
  more than eight flags, none is told. What it asks that isn't a flag isn't told at all, so a way may need more than the flags show.
- **All of it is a lead** from other projects' notes: the kinds of steps, how their numbers are laid out, and where a body's groups
  stand in a map's file. The job's log has the counts that bear it out or don't: jumps that lead nowhere, steps that no way
  leads to, steps passed over, and how many of the bodies' and groups' numbers begin as their map's do.
- **How it is tested:** events of random shape are gone through once by the reader and once step by step, for every state of their
  flags, and the ways have to give the same answer.

What EldenNet takes from it into the catalogue is marked as read in the script, until play confirms it.

en-0076 asks for the 417 rows that EldenNet binds today, 117 of the catalogue's characters and 300 of the personas.

**The owner's run (2026-12-24, game 2.7.2.0): the leads bear out.**

| | en-0076 |
|---|---|
| Time | 91 s, two passes over the maps' numbers of about 45 s each |
| Maps | 1,315 read, none refused; 34,852 characters, 5,238 of them in a group |
| Rows asked about | 417; 247 stand somewhere, with 300 bodies, 277 of them with a number of their own |
| A body's number begins as its map's | 266 of 277; a group's 28 of 29 |
| Steps found | 1,003, in 1,017 rows; 231 bodies of 220 rows |
| Switched off as the map starts | 230 of the 231, and 216 of those are switched on somewhere |
| Flags asked | none by 68 rows, one to eight by 912, more by 37; 610 different ones |
| Ways to a step | one for 710 rows, 12 at most; none past what the reader follows |

What bears them out best is the flags themselves. 2,504 of the 3,607 told lie in a character's own block of the lead file (O59):
1,575 in its first four, 929 among its stages. 156 bodies of 46 characters ask a stage of their own, and the places fit the quests.
448 steps are laid out otherwise than expected and 1,689 have too few numbers handed over; both are passed over. The findings are in
y1.65.

### 15.12 Faster: the index kept open, and several threads (devkit.18, DataPiler 0.2.66, DP51)

The owner asked for more of the processor's threads, with a slider (2026-12-24). A step that goes through every number a map can have
took 44 to 47 seconds on their PC, and `read_switches`, which does it twice, 91. Worked out from the time one look-up takes, some 42
of the 45 seconds were the same blocks of the seven indexes, opened again for each number (LIKELY).

- **The index's rows stay open** while the library's game is (§5, *Later*). In a look-up on an invented game this took 1.1
  microseconds instead of 212.
- **`en_dk_open_again`** gives a further thread the open game: it shares the install with its keys and rows, and has an Oodle, tiles and
  a shared script of its own. The two are closed in any order. The library itself still starts no thread. The checks: eight threads
  on one archive under the thread sanitizer, and six games at once through the C interface, one of them closed first.
- **`en_dk_there`** says for many numbers at once which of them have a placement file or a script, as 0 and 1. An archive that can't be
  asked counts as 1, so that the call for that number says why. It names no path and tells nothing that the calls for a single
  number didn't.
- **`en_dk_keep`** is a callback of the library's own that copies the records into a buffer. DataPiler's helper is Python, where one
  thread runs at a time: with a callback of its own for each record, four threads were slower than one.
- **Interface 13.** What the calls hand over is as before.
- **Not faster:** what waits for Smithbox (rows, loaded maps), and a sheet's heights, which are one long call.
- **On the owner's PC (2026-12-24):** a step that asks for every map now takes 0.5 seconds with 15 threads (§16.7), where it took 44 to 47.

## 16. The talk scripts (DP52)

The owner allowed them on 2026-12-24 ("Allow talk scripts"). DataPiler's DP52 holds the bounds: numbers only, of flags that a job
names; no text, no number of a line, no script's name and no talk's number.

### 16.1 What it takes, and what it leaves

A call names a map and at most 1,024 flags. It gets the steps that set one of these flags or clear it, each with the flags that the
script asks on the way there. The flags named are told, and eight others at most, else none (K583). Of each talk it also says that its
script is there. Everything else in a script stays in the reader: what is said, what is asked that isn't a flag, and steps that set
other flags.

### 16.2 The form

All of this is a lead until the first run. One binder a map (`talks_path`), with one file for each talk.

- **The file:** a head of 27 numbers, among them six pairs of a record's length and count. The records are machines, their states,
  the branches that lead from state to state, calls, and a call's numbers. A file that states other lengths is refused with its head
  in the counts, and so is the 32-bit form.
- **Words:** what a branch asks and what a call hands over are short programs for a pile of numbers. They are worked out with what
  the machine was handed. What can't be known counts as "either way", never as a guess.
- **Calls:** bank 1 kind 11 sets a flag, or clears it. Bank 6 calls another machine, and bank 7 says what it comes back with. How a
  call's kind tells the machine isn't known, so four rules are tried and the one that finds the most machines counts.

### 16.3 How a script is gone through

- It begins at each machine that no other calls. A machine that is called is gone through with the numbers that it is handed, since a
  flag to set is often one of them, and what it comes back with settles the branches after the call.
- The way to a step is that of the first arrival. A talk goes round in circles, and going round once more isn't followed.
- The ways are the event scripts' (§15.11): 16 at most and 48 flags a way. Past that only what all of them share is kept, with every
  other flag told as asked either way.
- One flag set in more than 32 places of one machine: the places that ask most are told as one.
- A talk stops at 100 million steps of work, a few seconds, and is counted as cut short. An invented talk of 300 machines and 2,900
  states took 3.3 seconds, and it is LIKELY worse than the game's.

### 16.4 What tells whether it was read rightly

The counts are there so that one run is enough even where a lead is wrong:

- scripts that don't come to the counts their own head states, and the head of the first one in each map that couldn't be read;
- states that nothing leads to, and calls of a machine that isn't there: next to none if the form is right;
- words that don't come out, with the bytes at which they stop;
- steps whose flag isn't settled, and which other calls and questions take one of the flags asked about, by bank and kind.

### 16.5 The checks

Invented talks alone. 400 random ones were compared with a run step by step for each of 16 settings of their flags: no step was missed,
and with one machine none was told too many. A fuzz target of its own (`dk_talk`), both sanitizers, and the thread sanitizer.

Interface 14: `en_dk_talks`, and `EN_DK_TALKS` for `en_dk_there`. The jobs `en-0077-dp52` and `en-0078-dp52` ask for 191 flags: the 148 of
Lore's sheet B59, and 43 that EldenNet has already, to see what else sets them.

### 16.6 Not seen

A flag that is set as a bit of a counter, and what a script asks that isn't a flag. A time that passes in a talk may change a flag that
was asked before it; the ways don't show where that is.

### 16.7 The run (DataPiler 0.2.67, en-0077 and en-0078; game 2.7.2.0; half a second each)

- **The form bears out.** 35 maps have a file, with 358 scripts, and all were read: 92,719 states, 28,109 calls of a machine and
  304,209 sums. No call was of a machine that isn't there, and every sum came out. 2,664 states have no way to them, 3 in 100.
- **One of the head's numbers isn't what it was taken for.** 357 scripts miss one or more of the counts that were expected there. As
  everything else fits, that is a wrong lead about the head and no wrong reading. The log left out the lines with the heads, as a word
  in them is also a name in the game; the next reader counts by itself which of the numbers it is.
- **6,060 steps set or clear some flag,** 36 of them one that isn't settled. In en-0078 four questions of the kind 47 take a flag asked
  about. That kind is LIKELY the value of a counter that begins at that flag.
- **Of the 191 flags 11 are set by a talk,** in 16 steps of four scripts, and none is cleared. What that means is in y1.68.

## 17. What an event asks before it sets a flag, and every flag of a named talk (DP53, DP54)

No talk sets a stage (§16.7): an event does, LIKELY once a flag of the conversation is set. To tell which stage is which, both halves
are needed. The owner allowed them on 2026-12-24 ("Allow both checks"); DataPiler's DP53 and DP54 hold the bounds.

### 17.1 An event's steps that set a flag (DP53)

- **What a call gets:** `en_dk_sets` names a map and the flags. It gets each step that sets one of them or takes it back, alone, in a
  range or as one of a range, with the event, what the event has waited for before, and the flags that it asks on the way there. The
  flags named are told and eight others at most, else none.
- **How it is found:** it joins two things the reader had. Which steps set a flag is §15.6's, and how an event asks, waits and jumps
  is §15.11's. The part that follows an event is now shared (`event_follow.hpp`), and so are the ways and the count of flags asked
  (`walked.hpp`, `hearing.hpp`), with the talks too.
- **What it can't see** is what neither half sees: a flag set by the game's own program, and a question that isn't about a flag.

### 17.2 The talks behind it

DataPiler's step `read_asks` makes a table of these flags, and `read_talks` can take its flags from there. So one job goes from a stage
to the event's question and on to the talk that answers it. The owner's run needs no second round. A flag that the job didn't name
itself counts towards the eight there too.

### 17.3 Every flag of a named talk (DP54)

`en_dk_talk_flags` hands over the flags that a wanted talk sets, clears or asks, in the order of its script, each once for each of
these. A flag that is read as the first of several in one number (kind 47, §16.7) is told as such. No way and no condition is told.
DataPiler asks for at most ten talks a job, those of EldenNet's characters, and gives 500 rows at most.

### 17.4 Which count is misread

The head of 357 scripts states a count that the reader gets differently (§16.7). `en_dk_talk_count` now has a number for each of the
ten things compared, with how many scripts differ in it, and the reader's own counts beside the first such head.

### 17.5 The checks

Interface 15, devkit.20. Invented events and talks alone: each step is found with the flags that were put before it, and the same ways
lead to a flag's step as to a body's in its place (§15.11). Both fuzz targets go through the new parts. DataPiler 0.2.68 was tried with the
real reader on an invented game, where an event waits for a flag that a talk sets. The jobs are `en-0079-dp53` and `en-0080-dp53`,
for 195 flags, and `en-0081-dp54`, for ten talks.

### 17.6 The run (DataPiler 0.2.68, en-0081 to en-0084; game 2.7.2.0; about a second each)

- **Both halves bear out.** en-0082 found 66 steps of 22 events for 101 flags, and 103 steps of 24 talks for the flags they ask.
  en-0083 found 101 steps of 30 events for 94 flags, and 217 steps of 44 talks. Of the 195 flags 137 are set by an event, and nearly every
  stage has the flag it waits for and the talk that sets it. What they mean is in y1.69.
- **The named talks:** en-0084 has seven whole, in 497 rows; three more would have passed 500. en-0081 has nine of its ten; one isn't there
  as a script.
- **Two kinds of question were the wrong way round.** Of a range of flags the scripts can ask whether all are set, all are clear, one is set
  or one is clear. The reader had the last two swapped. The answers show it: 20 first stages would have waited for every stage at once, and later ones for
  one of several stages to be clear, which always holds. The order is now 0 to 3 as just told; that 3 means "one is clear" is LIKELY, by
  what is left, as no answer shows it. In §15.11's run five bodies of 231 are touched, and none that y1.65 names.
- **What the head counts** (§17.4). 357 scripts differ in two counts and no more: the states and the places of branches. In the three heads the log
  tells, there are as many more states as there are machines (42, 36, 39) and one fewer than that more places. So LIKELY each machine has one
  record more behind its states, its first state again, with a list of places of its own. The reader now looks there, takes such a record for what
  it is only when its calls and branches are the same, and counts it. The next run's log tells whether the counts then come out.
- **Checked** on invented files that have such records, with each of the four things altered that must be the same (68615395).
- **Two jobs failed** at the very end, en-0079 and en-0080: a table's name was a word that also stands in one of the game's names. DataPiler's
  `tools/realcheck.py` now refuses a job whose tables aren't named by number.

### 17.7 The talks that are no map's (DataPiler 0.2.70, en-0090 to en-0095; game 2.7.2.0)

- **One file of talks belongs to no map.** It holds 7 scripts, the graces' talk and LIKELY Melina's among them, which makes 365. DataPiler had asked for the maps' files alone; it
  now asks for the numbers that no map has as well (its S129). The reader itself didn't change: it reads the file that it is given a number for.
- **The counts come out** for all 365 scripts, so the records behind the states (§17.6) are what they were taken for.
- **Time:** a job over every event and talk script takes about a second.
- What the answers mean is in y1.78 to y1.81.

## 18. A viewer for the game's images: the reader's half (O78)

*A note, 2026-12-24. Engine Support writes the page's half (their ESQ9; Engine has the proposal as ES25). Engine agreed on the same day (K655):
the viewer comes now, icons alone, in Developer mode and with the game closed. Where the reader was built otherwise than §18.1 to §18.3 say, §18.8 tells it. The
icons' layout was a lead until en-0088 (§18.7).*

O78 has the dashboard's tools show models, textures and texts. The texts and the map are there (§13.7). Images come next, as the reader
has nearly all they need. Models come later: of a model the reader gives the shape alone (§12.1), and the page would need a drawing
in 3D of its own.

### 18.1 What can be asked

Always a **kind** of ours and a **number** of the game's, never a path or a name, as §13.4 has it. The reader makes the path from the two by
one pattern a kind, as it does for a map (§12.1), so there is still no list of paths.

| Kind | The number | Where it lies (leads) |
|---|---|---|
| `icons`, first | An item's icon, which the game's own table of items holds | One binder in two files, like the map's tiles: one image is read without the others |
| `characters`, later | A character's model, four digits, which the maps' placement files hold | A pack of textures for each |

Three questions are added, and `v` goes up by one (§13.4; their fields as built: §18.8):

| To the child | Fields | The answer |
|---|---|---|
| `packs` | `kind` | `packs`: how many numbers of that kind the game has, and the `first` of them |
| `pack` | `kind`, `number` | `has`: whether it is there. `before` and `after`: the nearest numbers that are, or none. `images`: for each its `format`, `width`, `height` and `levels`, 128 at most. `more`: how many were left out. Body: their names, as the pack has them |
| `image` | `kind`, `number`, `image` (its turn in the pack), `level`, `column`, `row` | As `tile`: `seen`, how many pixels aren't wholly clear; body: 256 by 256 pixels, four bytes each, rows top first; none when `seen` is 0 |

- **One pack and one image at a time.** `before` and `after` let the page step on, as with the texts. No question gives a list of the
  numbers, and none looks for a word in a name.
- **The names** in an opened pack are the game's words, so they go in the body: to the page that asked, never in a head or a log.

### 18.2 What comes back

- **Levels** are the image's own, each half the size of the one before, down to the first that fits in one tile. GraceUI's maps allow such
  steps (WHY§734), and the page asks for the coarsest first. If an image has only its full size, the reader makes the smaller ones.
- **A tile** is unpacked by itself: 64 by 64 blocks, whatever the image's size. What lies past the image's edge is clear.
- **Pixels as they are stored:** red, green, blue and alpha, not worked into each other. So the page can show each by itself, which an image that
  isn't a picture (a surface's bumps, a mask) needs. The page is told the format's name and no more.
- **What can't be shown** is told as `unsupported`: images of several faces or slices, and those with more than eight bits a colour. The
  page says so in words.

### 18.3 Bounds

| | At most |
|---|---|
| An image's side | 16,384 pixels, as today (`TextureLimits`) |
| A pack, unpacked | 256 MiB for this tool, where the reader's own limit is 1 GiB: the job holds the whole process to 1 GiB (§13.2). A larger one is `too_large` |
| Packs in memory | One. It goes when another is asked for, and with the reader |
| Tiles in hand | Twelve, as the map's page has it (§13.2) |

### 18.4 What is never kept, and never offered

- No file, no copy between two starts, no download and no button that saves or copies. The tiles go as the map's do: with the reader, the
  agreement or Developer views (§13.7). The page keeps O78's two sentences and O75's line.
- The log has the question's word, the time and the fault: no kind, no number, no size and no name.
- Not in the game, and in none of the commands: they show nothing of the game.
- No question for all images of a kind, none for a small picture of each, and no search.

### 18.5 What is missing, and one run first

- **The formats.** BC1 and BC7 are unpacked today. The reader knows BC2 to BC5, and plain pixels in three layouts, but doesn't unpack them. As
  with the map (§12.1), an unpacker is written only for a format that is met.
- **The patterns.** Whether the icons and the characters' packs lie where the leads say, how many there are, how large, and with one level or
  several.
- **So one short run on the owner's PC,** before the page: counts alone. For each kind, how many numbers have a pack; of up to 200 packs,
  spread evenly, how many images of each format, of each size and with how many levels, and the largest pack. No name, no
  number of an item and no pixel leaves the PC. That is a new question to the owner's files, so it needs their word: DP55, asked once Engine agrees.
- **Then,** each with its fuzz target or in one that is there: the tile's unpacker, the formats that were met, the three questions
  (`dk_messages`), and invented packs for the tests. No new library.

### 18.6 For Engine to answer

1. Whether the viewer comes now, or waits. Nothing that is planned needs it.
2. Whether `characters` is wanted at all in the first version, or the icons alone. Recommended: the icons alone, as the smaller step that shows
   whether the page is of use.
3. Whether the run's question may go to the owner.

**Answered by Engine, 2026-12-24 (K603):** (1) it waits: O78 stands, but the playable version and the talks come first. (2) The icons alone in
the first version. (3) DP55 may go to the owner, though not as a round of its own: it is asked when the next job for DataPiler is ready
anyway, and the counts run along with that job.

### 18.7 As built: the count (DP55)

The owner allowed the count on 2026-12-24 ("Allow both"), and it goes along with the next run (en-0088, DataPiler 0.2.69 with devkit.22).

- **In the reader:** `image_forms`, and `en_dk_forms` in the library (interface 16). It counts by itself and hands over finished counts, so no number of an
  item or a character leaves the library, not even to DataPiler on the same PC. An icon's number is read from its file's name by one pattern, and a
  character's packs are found by trying each number of four digits.
- **The leads it tests:** three places for each kind (icons: high quality, without a quality, low; characters: high, low, without). A kind that lies in none of them
  is an answer, not a fault. Packs in the icons' binder that are no icon by their name are counted apart, and opened only when there is no icon at all.
- **What is counted:** of up to 200 packs of a kind, spread evenly, how many images have which format, size and number of levels; the packs that could not be
  read, with the first reason; the images of several faces or slices; and the largest pack, unpacked.
- **No new parser.** It uses the readers for the binder, the packed file, the pack of textures and its images, each with its fuzz target.
- **What the run told (en-0088, y1.76):** the leads hold for both kinds, each with a pack in high and one in low quality, and none in the place without one. Of 200 icons'
  packs every image is BC7 with one level, 1024 pixels a side in high quality and 512 in low, and the largest pack has 1,048,802 bytes. So the page
  needs **no new unpacker** for them. The characters' textures are BC7, BC1 and BC4 but for 25 of 2,928, up to 4096 × 2048 and 27.2 MB a pack.

### 18.8 As built: the reader's half

Built on 2026-12-24 (feat/quarry 77391cf1) and tested on an invented game. Agreed with Engine Support beforehand: `quality` and `stored`.

| To the child | Fields | The answer |
|---|---|---|
| `packs` | `kind` (`icons`) | `packs`: how many different numbers have a pack. `first`: the lowest of them, or none |
| `pack` | `kind`, `number` | `quality`: `high`, `low`, or none when nothing lies under that number. `why`: `ok`, or a fault's word when this pack can't be read. `before` and `after`: the nearest numbers with a pack, or none. `images`: for each its format, width, height, `levels` and `stored`, 128 at most. `more`: how many were left out. Body: the images' names, a line each |
| `image` | `kind`, `number`, `image` (from 0 to 127), `level` (0 to 6), `column`, `row` | `seen`, and a body as `tile`'s |

- **Which pack.** The high quality counts. The low one is read only where the high one is missing, and the answer says so. Both lists are read once and kept, and
  so is one pack. A second file of the same number in one list is passed over, and so is one whose name has no number.
- **A broken pack** is told in `why`, with `before` and `after`, so that the page can step past it. A `fault` answers `pack` only when the list
  itself can't be read. This stands in place of §18.1's `has`.
- **`levels` and `stored`.** `stored` is how many the file has. `levels` is how many can be asked for, and it follows from the size alone: each half of the one before,
  rounded down but never 0, to the first that lies in one tile. 0 means that the image can't be shown: its format is still told, or `other` and no size when
  its head can't be read. One header (`en/dk/messages.hpp`) reckons levels and tiles for both sides.
- **Which level is shown.** The image's own where it has it. Any other is made from the smallest that it has: each pixel is the mean of those it stands for, a colour counted
  by its alpha, and the last of a row or a column takes in the odd ones at the edge.
- **What is unpacked:** BC1 and BC7, and of those only the blocks under the tile, a strip at a time. All else is `unsupported`: the 200 icons that were
  opened are BC7 (§18.7).
- **Past the edge:** a tile there has `seen` 0 and no body. A level or an image that isn't there is `not_found`.
- **Names:** a control character is made a space, so that each name keeps to its line.
- **The self-test** has no part for the icons. The viewer tells for itself what it can't read, and a new part would change the page Tools › Devkit.
- **Time,** on this container: 1 ms for a tile of 1,024 pixels a side at full size, 17 ms for its smallest level. An image of 16,384 a side with one level
  takes 7 s for its smallest, near the dashboard's 10 s; of the owner's 200 icons that were opened none has more than 1,024 (§18.7).
- **Tests:** each message there and back and each rule broken in turn; the lists' order, the two qualities and the numbers beside one; every tile of every level against the
  whole picture made smaller; the program itself through its pipes, with a wide picture, a small one, a form it can't show, a broken pack and one that is too large. The fuzz targets
  `dk_messages`, `dk_pixels` and `dk_texture` cover what is new. There is no new parser and no new library, and DataPiler's interface stays 16.

### 18.9 As built: the page (engine 2d7b0afb)

Tools › Game pictures, the third viewer, by Engine Support; off game, in the browser on this PC alone, behind Developer
views (O78, O79). The icons alone (K603).

- **What it is for.** To see the picture that a number in the game's own tables means, so that a mod's or a report's number
  can be checked without another program. One picture at a time: no list of the numbers, no small pictures side by side,
  nothing to copy, save or download.
- **How one chooses.** A number, typed, with Show; Previous and Next go to the nearest number that has a picture. What the
  pack of that number holds stands in a table, each with its size and form. Those names are on the page alone: in no log,
  no head and no address.
- **How it is shown.** On GraceUI's map block, which was there already. A map's levels stand in the page's description and
  can't change with the picture, so one square of 16 by 16 tiles (4,096 pixels a side, five levels) serves for all: the
  picture lies in its top left corner at the level where its longer side just fits, and each of its own levels (§18.2) is
  one of the square's, tile for tile. Finer than its full size, `eldennet.dll` repeats the pixels of a tile it has, with
  hard edges, so that single pixels can be seen; the reader is asked nothing for that.
- **What is see-through** shows the page's ground behind it, and the page says that the picture has such parts. The four
  colours each by itself wait for a kind that needs them.
- **What goes when.** Another picture, the agreement taken back, Developer views off, the reader's end: the map's revision
  goes up, and GraceUI lets its tiles go. Nothing is written to a file. The log has "picture", the time and "ok" or the
  fault's word.
- **Words for what can't be shown.** No picture under the number; a form the viewer can't show; a pack too large; and the
  faults' words that the other two viewers have.
- **Two commands made one.** A text and a picture were each asked for by a command of its own, which made a seventeenth
  sensitive command, one more than GraceUI takes of a space (WHY§1779).
- **The checks.** No file of the game's in any: invented packs (a gradient, a small one, a wide one, one with see-through
  parts, one too large, a form nobody knows) in the unit tests; the page through the DLL with an invented game
  (`launcher-eldennet-devkit-page`); the browser's table of what the pages say.
- **Not seen yet:** the page with the real game's icons. The count (§18.7) says that all are of one form, which the reader
  has, so nothing is expected to be missing (LIKELY).

**Open, for later.** Which kinds come after icons (recommended: only those a mod's author looks up by a number), and
models, a job of their own.

### 18.10 One small picture at a time, for a list of things (K1333.2, 2026-12-27, `test/small-pictures`)

For the grid of a merchant's wares that the owner wants on the floating panel (proposal 0024 §6). The owner
allowed the reading of the wares on 2026-12-27 (O285), and the viewer of §18.9 stays as it is.

- **Asked** (`small`, the messages' version 14): the kind, the number, and the longest side wished: 64, 128 or 256 pixels.
- **Answered:** how wide and how high the picture became, how many of its pixels can be seen, and the pixels, row by row.
  No tiles and no edge to cut off. The shape is kept: the sides are halved as often as both need to fit, so a square icon
  fills the side wished, and one that is smaller already stays as it is. A picture that is wholly clear comes without
  pixels. No name comes with it.
- **Which picture:** the first of the number's pack, from the low quality where there is one: 512 pixels a side are enough
  for 256, and they unpack in a third of the time (y1.214). Where the low quality is missing, the high one serves.
- **One question for each,** where the viewer needs two (the pack, then a tile). At most 256 KiB an answer.
- **What is kept:** nothing. The pack is let go with its answer, and the one that the viewer looks at stays in hand. Whoever
  asks keeps what it shows, in memory, while it shows it.
- **Faults:** `not_found` for a number without a picture; else the words of §18.2.
- **Which numbers have a picture** (`pictured`, version 16, asked for by Engine Support in ESQ60, `test/persons-list`): up to
  512 numbers, each once and rising, come back as those of them that have one, in either quality. Nothing is read of the
  packs, so it doesn't say that a picture can be read, and nothing is told of a number that wasn't asked. It lets EldenNet
  find the place of a thing's picture in the game's sheets by itself: where nearly every thing's number has a picture,
  and the numbers differ.
- **The checks,** with invented packs: the low one before the high; the high one where the low is missing; every side; a
  picture that isn't square; one that is smaller than was asked; the viewer's own picture right after a small one; a pack
  that isn't one, and one too large. The tests fail with the high quality taken first, with one halving too many, and with
  the rows taken in the wrong width.

## 19. A viewer for the game's models (O78)

*A draft of 2026-12-24, answered by Engine the same day (§19.6). Built on 2026-12-26 after the owner's "go for it": §19.7 has what was built, and where it differs from
§19.2.*

O78 has the dashboard's tools show models as well, and S7.12.k has them last. The owner would also like a step of the journey to have a picture
of its character, place or thing drawn from the game's own model, after the alpha (O213; S17.3.i). Both need the same drawing.

### 19.1 Who draws

| | The reader draws, and the page gets a picture (**recommended**) | The page draws, and gets the shape |
|---|---|---|
| What leaves the reader | 512 by 512 pixels, as an icon's tiles do | Every corner and every triangle |
| Against O75 and O78 ("never exporting") | Holds: a picture is not the model | Weak: whoever has the shape in the browser is one step from a file of it |
| The page | An image, as on the icons' page, and buttons to turn it | Drawing in 3D of its own, new for the dashboard, and hard to test here |
| Turning | A picture for each step | Smooth |
| S17.3.i | The same code makes the picture for a step, with no browser and no graphics card | Nothing |

What the first way costs was tried: a ball of invented triangles, drawn at 1024 by 1024 and halved for clean edges, one thread, on this container.

| Triangles | One picture |
|---|---|
| 100,000 | 41 ms |
| 2,000,000 | 89 to 97 ms |
| 5,000,000 | 143 to 239 ms |

So a step of a turn takes less time than the page's question and answer feel like, and the reader needs no new library for it.

### 19.2 What can be asked

As for the images (§18.1): a kind of ours and a number of the game's, no path, no list and no search.

| To the child | Fields | The answer |
|---|---|---|
| `models` | `kind`, and `after` (a number, or none) | how many numbers have a model, and the first of them after that one: the page steps through without a question for each number that has none (Engine) |
| `model` | `kind`, `number` | whether it reads and why not, the numbers beside it, its size in metres, its pieces (meshes), its corners and triangles |
| `view` | `kind`, `number`, `piece` or all, `turn` and `tilt` in steps of 15 degrees, `near` (one of four) | one picture of 512 by 512 pixels, which is just what an answer may hold (1 MiB, §13.4) |

`characters` alone at first: their numbers have four digits, so the reader can find which there are by trying each, as it did for the count (§18.7).
Weapons, armour and things come later if anyone wants them. Pieces of the map aren't for looking at one by one: the map's page shows the land.

### 19.3 What is shown, and what isn't

- **Clay.** One grey, lit from where the eye is, each triangle by how it faces. That needs the corners and the triangles, which the reader has (§12.1).
- **No textures at first.** They need where each corner lies in its picture, the materials, and a table that says which picture belongs to which material: two more kinds
  of file with a reader and a fuzz target each. Asked again once the clay has been looked at.
- **One pose,** the one the file has. No movement.
- **All pieces or one.** A character's file may hold pieces that the game never shows together, such as two heads. *A lead.* So the page can show one piece alone, by its turn.

### 19.4 What isn't known yet

1. Whether a character's model lies where the lead says, in a binder of its own under its number.
2. Whether every piece's corners are in the model's own frame. *A lead:* some hang on a joint and count from there. Then the reader has to read the joints, of which it checks
   only the size today; without them such a piece would lie at the feet.
3. How large they are, and how many can't be read.

One count on the owner's PC would tell, as DP55's did for the images: of up to 200 characters, spread evenly, how many read, how many pieces, corners and triangles, how many pieces hang on
a joint, and the faults by kind. Counts alone, with no number of a character. It would be a new question to the owner's files (the next DP number), and go along with a job that is
needed anyway.

*Later (2026-12-25):* allowed (DP57) and built: `model_count` in the devkit, `count_models` in DataPiler 0.2.72, job `en-0112`. The reader now takes each piece's joint and the joints'
places out of a model. The count also tells how many pieces hang on a joint that lies elsewhere than at the model's own origin: only those would be drawn in the wrong place without the joints.

*Answered (2026-12-25, `en-0112`, game 2.7.2.0, 2.6 s):* 426 characters have a model where the lead says, one in each binder. Of the 200 opened **none failed and no piece was broken**.

- All 2,835 pieces tie each corner to joints, and none hangs on a single joint. So point 2 is settled: the corners stand in the model's own frame, and a drawing at rest needs no joints.
- Size: 15 models have up to 10,000 triangles, 85 up to 50,000, 87 up to 200,000 and 13 more than that. The largest has 521,337 corners, 429,859 triangles and a binder of 37 MiB, well inside the bounds of 19.5.
- So nothing technical stands in the viewer's way. It still waits for the owner's yes.

### 19.5 Bounds

- `ModelLimits` as today (4 million corners, 16 million triangles' numbers), and 256 MiB for a character's binder. One model in memory, gone when another is asked for.
- A corner's place that is no finite number refuses its piece, as today. A triangle that covers nothing is passed over; one that reaches over the picture's edge is cut to it before a pixel is
  counted, so that no number in a file makes a loop longer than the picture is large.
- The drawing gets a fuzz target of its own, and invented models with a known picture for its tests.
- Never kept and never offered: as §18.4.

### 19.6 Engine's answers (K688, 2026-12-24)

1. **Now or later?** Later, as recommended: after the owner has seen the icons' page and has the playable version working. Nothing planned for v1.0 needs it.
2. **Does the reader draw?** Yes (§19.1): a picture is not the model, which is what O78 asks, and the same code serves S17.3.i.
3. **Characters alone, in clay, in one pose, whole or by piece, at first?** Yes.
4. **May the count (§19.4) go to the owner with the next job that is needed anyway?** Yes, with a DP entry of its own and the owner's Allow, asked together with that job and never alone.

### 19.7 As built (`test/models-page`)

Tools › Game models, the fourth and last viewer; off game, in the browser on this PC alone, behind Developer views and Safe use, as the other three.

- **What it is for.** To see the character that a number in a mod, a table or a report means. One at a time: no list of the numbers, nothing to copy, save or download.
- **The drawing** (`devkit/src/model_view.cpp`). Clay, lit from the eye: a grey of 45 where a triangle is seen edge on, 230 where it faces the eye. Seen from afar, without perspective, so a
  length is the same near and far. The square fits the model's whole box however it is turned, so nothing jumps in size between two views. Each pixel is the mean of two by two points.
- **A tile at a time, not one picture of 512 pixels** (another way than §19.2). The page shows the model on the same square as an icon: 16 by 16 tiles, five levels. So the page needed nothing new from
  GraceUI, one can zoom in as far as 4,096 pixels a side, and no `near` is asked for. K970 agreed.
- **What is asked** (the messages' version 8): `models` (how many, and the first), `model` (does it read, the numbers beside it, its size, its pieces) and `view` (one tile: number, piece or whole, turn, tilt, level, column,
  row). There is no `kind`: characters alone. The reader keeps one model and one view of it, and lets go of them when another is asked for.
- **How one chooses.** A number with Show; Previous and Next; a list of the ways to turn it, 15 degrees at a time to each side, up and down, half round, and back; a list of the pieces, with the whole at the top. Another
  number keeps the side it is seen from. Two quick turns are two steps, also while a model is still being read.
  *Later (2026-12-26, ESQ33):* the list of ways stands right under the picture, so that each press shows what it does. Buttons of their own beside Previous and Next would take four commands more, and one is left.
- **What goes when.** Every view is a revision of the square, so GraceUI lets the last one's tiles go, and a tile that is still on its way for it is not shown. While another model is read, no tile
  of the last one is asked for: the reader keeps one model, and would read the last one a second time for it. The log has "models", "model" or "tiles", the time and "ok" or the
  fault's word: no number.
- **Words for what can't be shown.** No model under the number; one too large; one that can't be read, with the way on to its neighbours; a piece that can't be read, by itself or left out of the whole; a piece
  without a shape.
- **Commands.** Three, by letting one do three things' work (a number, a piece, a turn). A space may have 24 sensitive ones, and the closed game's pages now have 23: *the next page of tools has one left*.
- **Time,** on this container: 10 to 14 ms a tile with 254,372 triangles, 115 ms the slowest with 4,047,272. The largest of the game's characters has 429,859.
- **The checks.** No file of the game's in any: an invented model of three pieces, one of them broken, against a picture painted by the test's own arithmetic, to the byte, in the unit tests, through the
  reader's process and through the page (`launcher-eldennet-devkit-page`); a fuzz target of its own (`fuzz/dk_model_view`).

**Looked at:** an invented figure of rounded pieces, with a nose, a shield and a sword, from six sides on a dark ground. Its pieces are told apart by their edges, a turn to the right brings the near side to the right, and
nothing is mirrored: the sword stays in its right hand.

**Not seen yet:** a real character on the page. Two things wait for the owner's first look:

1. *Which way a file faces.* At the start the eye looks from +z. If characters stand with their back to it, the start is turned by half: one number.
2. *People in armour (LIKELY).* Many named people share one body, and their armour comes from other files. Their number shows no picture of them. That matters for S17.3.i, not for this page.

### 19.8 The game's own colours (the owner: "Add colours", 2026-12-26)

**The way from a piece to its colours.** Every step is a lead from other projects' notes until the count below bears it out; the code is our own.

| Step | Where | Lead |
|---|---|---|
| A piece names a material | the model | a number into the model's list of materials; each has a name, a path of the game's makers |
| The material's file | `/material/allmaterial.matbinbnd.dcx`, and one binder for each expansion | found by the last part of that path, without its ending |
| The picture of colours | the material's file | its list of pictures, each with a kind and a path; the kind says "albedo", or the name ends in `_a`. A path that the model gives itself goes before it |
| The picture | a pack of pictures | beside the model; the character's own pack, in high quality or low; another character's, whom the path names; the one that bodies share; one piece of clothing's; an asset's. By the name alone, for the path leads to no file of the player's |
| Where a corner lies in it | the model | two numbers with every corner, 2,048 for once across; beyond that the picture begins again |

**The count first (DP64, job `en-0119`).** `colour_count` in the devkit, `count_colours` in DataPiler 0.2.76. Of the same up to 200 characters as DP57's: how many pieces get to their colours, where the others stop, whose the pictures are, in which
kind of pack they lie, in what form the corners' places are, and the formats and sizes. Counts alone: no number of a character, no name, no path and nothing of a picture. Most pieces of a lead that fails stop at the same step, so one run says which
step is wrong. Characters' pictures are BC7, BC1 and BC4 but for 25 of 2,928 (`en-0088`), and the reader unpacks the first two.

*Answered (2026-12-26, `en-0119`, game 2.7.2.0, 7.5 s):* **the way holds.** Of 2,835 pieces of 200 characters 2,774 get to their colours, 13.9 of 14.1 million triangles.

- *Where the 61 others stop:* 17 have a material without colours, 29 one that leaves its picture open, and 15 pieces of one character name a picture that no pack has. No material is missing, and nothing was broken or in a form that can't be unpacked.
- *Where the pictures lie:* 2,095 pieces in the character's own pack, 305 in another character's, 369 in the one that bodies share, 5 in an asset's; none beside the model and none in low quality alone. No piece of clothing's pack was needed.
- *The corners' spots* are there for every piece, always in whole numbers, 2,048 for once across, one to six for a corner: the first is taken. 43 pieces reach over more than eight pictures, so the picture has to begin again beyond its edge.
- *The pictures:* 1,109 in BC1 and 146 in BC7, up to 4,096 by 4,096, all but a few with every smaller copy. One character's packs take 71 MiB at most, unpacked, and a character took 29 ms, packs, pictures and all.
- *Clear parts:* 418 of the 1,255 pictures have some, 145 more than half. So hair and cloth are cut out by them (LIKELY; the owner's first look will tell).
- *More than one picture of colours* stands in the materials of most pieces, 2,275 of them with three or more (LIKELY layers, for dirt, blood and the like). The first is drawn.

**The drawing after it.**

- The clay's light stays and lies over the colours, or a dark coat would show no shape. No shine, no roughness, no bumps, no glow: a picture to know somebody by, not the game's own.
- A pixel is taken from the copy of the picture that fits the zoom, so a view of the whole model needs the small copies alone. Only the pictures of the pieces that are drawn are unpacked, within a bound, and they go with the model.
- Where a picture is more than half clear, nothing is drawn, if the count finds such pictures: hair and cloth are often cut out so.
- A piece that doesn't get to its colours is drawn in clay, and the page says how many are. Never a colour that we made up.
- The page gets no command more (19.7): colours are shown where there are any.
- The same rules as for the shape: nothing kept, nothing offered to save, no name of a picture in a log or on the page.

*As built (2026-12-26, `test/model-colours`; `skin`, `model_colours` and `model_view` in the devkit, messages version 9):*

- **Colours.** `ModelColours` goes the counted way for every piece when the model is read, keeps a copy of each picture it needs (256 MiB at most) and lets the packs go. `Skin` unpacks 64 by 64 pixels at a time, where the drawing looks. One tile may unpack 32 million pixels, and before the next one all goes when more than 96 MiB are kept.
- **Which copy:** for each triangle the one with one to two of its pixels to a point drawn, across and down.
- **Light:** a colour is whole where a place faces the eye and falls to four tenths at an edge. No other light.
- **Round shapes look round.** The light at a corner is the mean of the triangles that meet there, by their size, but for those that lean away from its own by more than 60 degrees. The model's own directions aren't read: they would be one more lead, and this needs none.
- **Cut out:** nothing is drawn where the picture is less than half there, or a quarter in the small copies, which blend hair with what is beside it. A piece whose picture is clear at more than 19 of 20 of its triangles is drawn whole: there the clear part must mean something else.
- **The page** has a column in the pieces' table that says how each is drawn: in its colours, as grey clay, or not at all.
- **The list of all materials** takes 102 MiB and is kept from the first model on. The base game's binder alone takes 74 MiB unpacked (`en-0119`), so it is read with the wider bound of 256 MiB, packed and unpacked; under the usual one of 64 every character of the base game would have stayed grey.
- **Time,** for an invented model of 431,200 triangles, as large as the game's largest, with fourteen pictures of 4,096 by 4,096: 39 ms for the directions, then 28 to 55 ms a tile and 67 at most, on the machine it was built on.

What only the owner's look can tell: whether the cut-out is right, whether the first picture of several is the one to draw, and whether pieces that the game never shows together make the whole hard to read.

**Not in it:** the armour of named people (§19.9).

**By name (2026-12-26, `test/models-people`).** The page has a table of EldenNet's own people who have a model of their own, each with a Show button, and it says whose model is shown. Nothing new is read for it: a person's number is reckoned from the verified rows of our own identity files (y1.169: a row below 100 million, without its last four digits). The names are those of Characters › Named NPCs, the first meeting's, whatever a later stage calls the person: so Renna. **A model can tell more than a name does,** so two rules keep people off the list (Engine Support's, on merging): whoever also has a row on the shared human body, at any time, as `rya`, `sellen` and `boc` have; and whoever's model another of our people has too, as `albus` and `pidia` do. That leaves 19 people and 23 numbers. "Whose it is" follows the same list, and a number typed by hand shows its model with no name. It is no list of the game's: whoever isn't EldenNet's is still found by number alone. It takes no command more, as a row's button uses the command that a piece's does.

### 19.9 People in what they wear: what it would take (a design, not decided)

Of 43 of EldenNet's people whose bodies the placement files name, 17 have a model of their own (y1.169), and the page shows them as they are. The other 26 share one human body, number 0. What makes them themselves LIKELY lies in four other models (head, chest, arms, legs), and in a face and hair that the game shapes from numbers. The first four are models like any other, in binders of their own, so the drawing is there already. What is missing is who wears what, and that stands in the game's data tables.

| Way | What it is | For and against |
|---|---|---|
| (a) The reader reads the data tables from the player's own file | One file, encrypted with a key that the game's own program holds. The reader would find that key as it finds the archives' keys: it tries what the program holds, and keeps it no longer than the reading | Works with the game closed, for everybody, and follows a game update by itself. It is a new kind of reading, which §12.1 left out until someone needed it: the owner decides |
| (b) A count and a pick in DataPiler, and the numbers in EldenNet | Four numbers for each of EldenNet's people | Quick. But they are the game's numbers in our repository, they grow old with an update, and nobody else gets their clothes |
| (c) EldenNet in the game writes down what somebody near wears | From the tables it reads in memory already | Only for whom the player has met, and a new file of the game's facts on the PC |

**Recommended: (a),** and only after the owner has seen a model with its colours: what the page shows for number 0 isn't known. The first step would be a count again: does the key turn up, how many tables open, and of how many of EldenNet's people the four numbers lead to a model.

**Face and hair are another matter.** The game bends one face by some hundreds of numbers. Leaving that out gives everybody the same face, under their own helmet or hood; hair is a model of its own and may do without. So a person whose head is bare would not look like themselves, and the page should say so.

## 20. The game's own lines, in order: what the reader can tell, and what is missing (O256)

*A page for Engine (K807), 2026-12-25. Nothing of it is built but a trial of 20.2 (2) on invented scripts (20.6). A lead here is a guess that a count has to bear out.*

O256's first step needs two things while the game runs, read only: which line of the game's own a person would say next, and that line's
text. Neither the numbers nor the texts go into a file of ours, a log, a report or a message (WHY§1571).

### 20.1 What is there today

| Step | Today | Where |
|---|---|---|
| Whose talk it is: from a body to its talk's number | Yes, from the files (§12.1): a placement has its body, row and talk. The dashboard's child isn't asked for it yet | the devkit |
| The talk's script | Yes, all 365, half a second for all of them (§16.7, §17.7) | the devkit |
| The flags the script asks | Yes, which they are (§17.3), and their values in the game: at most 2,048 watched at once, and a talk asks some 70 | the devkit, then the reader in the game |
| **Which way the script takes with these values** | **No.** It follows every way that could be taken, with no value at all | missing, 20.2 (2) |
| **Which of its steps speaks a line** | **No.** Such a step is passed over today: DP52 leaves what is said out | missing, 20.2 (1) |
| **From a line's number to its text's number** | **No.** The two differ (y1.39). One row of the game's talk sheet lies between them, 10,309 rows, all but one with a text's number (WHY§24) | missing, 20.2 (3) |
| The text by its number | Yes, in the game and off it (§13.4), up to 256 bytes in the game; a longer one has to be allowed for | both |
| The line being spoken now | Yes: `talk_line`, confirmed; it goes up by one from line to line (WHY§1306, WHY§1309) | the reader in the game |

So: which line comes next, no, though most of the way is built. The text, yes, once its number is known; the step to that number is missing.
**Off game it can't be told at all:** the flags are in the save, which nothing of ours reads.

### 20.2 What is missing

1. **The step that speaks.** One kind of call hands over a line's number. It is found by a count, without anybody's list: the kind whose first number is
   nearly always a row of the talk sheet. *A lead:* one call speaks a run of rows, each one higher than the last, until a number has no row; the line's
   number in the game goes up by one just so.
2. **A run of the script with real values.** What is built works words out already, so the new part is a runner that takes one way: with the flags as they
   stand, somebody near who presses the talk key and hears it out. It gives the lines in order until the script waits for something else: a choice, an
   item, a distance, or the end. A question that isn't about a flag and isn't one of these stops it, and it says "not known", never a guess. Which kinds
   of question stand on the way to a line has to be counted first.
3. **The talk sheet's row.** The reader in the game reads rows of three tables today: the characters, the map's points and the graces. A fourth needs its row's size and
   the place of the text's number in it. That place shows itself: it is the field whose values are numbers of the talk table (y1.39). The table is read in memory and not from
   the files, whose container has a key of its own, and a mod's own table is read rightly too.
4. **A question to the child** (§13.4): `lines`, with a map, a body and the flags that are set. The answer is the lines' numbers in order and why it stopped there.
   *Built (2026-12-25, `test/next-lines`):* the messages' version 3. The talk is told by its own number, or by a map and the body's number or row. The answer has up to 32 lines before the choice, the answers with their texts' numbers and the lines behind each, and one of a few words for why it
   stops. The process answers "unsupported" until the leads of 20.9 are settled.

### 20.3 How far ahead it can tell

- **To the end of the talk that the person would hold now, and no further.** At its end the script sets a flag, an event script answers that (§17), and the next talk hangs on
  what the event does. Nothing is written in the first step, so the event never runs. The quest stands where the game has it, as the decision wants.
- Within the talk it goes on past the script's own flags, taken as set for the run alone. That way "told as far as here" and "what comes next" work with no write.
- **What the game has spoken itself counts as told** by two signs: the script no longer leads to it once its flag is set, and in the middle of a talk `talk_line` says where it is.
- **What was told in the chat** only EldenNet knows, and the journey has to remember it, or a person tells it all again the next evening. A line's number would then stand in
  a file of ours, on the player's PC. A mark that can't be read back (a keyed hash of it) does the same. For Engine to rule.

### 20.4 How it is proved without a number leaving the PC

In a trial build the runner works along while the owner plays and nothing is shown. Each time the game speaks a line, it is compared with the one that was said to come next. The
log gets counts alone: right, wrong, not known, and the kind of question that stopped it. An evening with some talks says more than any job off game, and it
is the check that has to pass before a person tells a line.

### 20.5 For Engine, and then for the owner

1. **The line's text goes to the player's model.** To be told in other words it has to stand in the prompt, and with a model in the cloud it leaves the PC. "Never carried" was
   said of our files, logs, reports and messages. The setting's own words should say so, and the owner should know it before step one is built. (Which texts of the game go there today wasn't looked at.)
2. **The log download (O258)** holds the requests and replies, so it would hold these prompts, and the owner sends such files to us. The block has to be left out where calls are recorded. A recorded session
   (`debug.record_sessions`, off by default) holds `talk_line` already, which WHY§1571 wants kept on the PC: it should stay out of the download, or be written as "a line" alone.
3. **What the owner has allowed so far doesn't cover it.** DP52 leaves "what is said" in the reader, and "anything else in a talk script needs asking again". O256 is the owner's own wish, but the counts of
   20.2 are a new question to their files: which kind of call speaks, whether its rows run on by one, which kinds of question stand before it, and which field holds the text's number. Kinds and counts alone, no
   line's number and no text. It would be the next free DP entry, asked with a job that is needed anyway.
4. **Order of work, if it goes ahead:** the count; the runner on invented talks, with its tests and a fuzz target; the talk sheet's row (Lodestar's layouts); `lines`; the trial of 20.4; the prompt's part last.

### 20.6 The trial of the run (K811, 2026-12-25)

20.2 (2) is a day's work and not a week's: it stands on `test/next-lines`, with tests and a fuzz target, on invented scripts alone. No program links it, and it has read no script of the game's.

- **What it is given:** the script, a way to ask a flag's value, answers to questions that aren't about a flag, and which call speaks. A question without an answer stays unanswered.
- **What it tells:** the calls that would speak, in order, as places in the script; why it stopped; which flags the script would have set on the way. A line's number exists in memory alone. Nothing is written.
- **Why it stops:** the talk is over; the talk key would be pressed again; it came round; the script waits; it asks a flag or a question that isn't known; it does something that isn't read here.
- **What holds in every case tried:** with fewer flags known it tells fewer lines and never another one (3,000 random scripts in the tests, 3.6 million inputs in the fuzz target). So a wrong line can come from a
  wrong reading of how scripts run, and not from a value that is missing.
- **What is still a guess:** how a script runs. A machine looks at its branches once a step, the first that holds is taken, and a machine that it calls goes on beside it until its caller moves on. The trial of 20.4 is the check of that.
- **What it costs:** 170 ms for the longest run allowed, 4,096 ways taken with 200 questions before each (measured here beside a full build). A talk of the game's asks some 70 flags in all, so LIKELY a few milliseconds. It belongs in the devkit's process, not on a thread of the game's.

### 20.7 The subtitle at the bottom of the screen, and the recording behind a line (K811, K818)

What the files can say, and what other projects' definitions say, which is a lead until our own reading bears it out.

| Question | Answer | How sure |
|---|---|---|
| Does a talk's subtitle have a menu file of its own? | **Not known from the files.** The devkit reads no menu file, and none of our jobs has counted them. In the game the menus' object keeps two states, one for a talk's line and one for an event's line (WHY§1001), so the two are told apart there | the states: confirmed in play for a talk, LIKELY for an event |
| Is there a field in the talk sheet's row that hides a line? | None is known. The definitions have one for the contrary: a line that is **shown even when the player has turned subtitles off**. How many rows have it isn't counted | lead (ER03 §3.1) |
| Can a talk's script speak a line without its text? | The call that speaks hands over a row, and the row has both the text's number and the voice's. One row of 10,309 has no text's number (WHY§24). No other way is known to us in a talk's script | FACT for the count, lead for the rest |
| Does the game itself do so? | An event's script can play a voice as a sound on a body, LIKELY without a subtitle (ER03 §6). Whether one of the game's does isn't counted, and would be a new question to the owner | not known |
| Do the choices of a talk come the same way? | No: their texts lie in another table than the lines' (33 and its additions; the lines' is 1). So a text held back by its table and number leaves the choices alone. **The table alone doesn't tell whose line it is:** a foe's words in a fight are LIKELY lines of the same table | FACT for the tables' numbers in the definitions, LIKELY for the use |

- **What follows for O256's second switch.** The game's own subtitle option, (b) and (c) there, would still show the lines that are always shown. Holding a text back by its number, (a), would not have that gap.
- **From a voice's number to its recording,** five steps, of which the reader has the first ground only:
  1. The talk sheet's row has the voice's number beside the text's (WHY§24).
  2. The sound's name is LIKELY made of that number, and the sound data knows it by a hash of the name, whose formula is public and was recomputed (ER03 §4.1).
  3. The recordings LIKELY lie in the two archives in a folder below the game's own. **Both opened in the key check** (y1.6), so nothing new is needed to reach them.
  4. A bank in there lists its sounds: the hash leads to an action, that to a sound, that to a piece of audio, either in the bank or in a file of its own. Which bank belongs to whom needn't be known: the lists of all voice banks,
     read once, give the way from a hash to its audio. Banks are told by their first bytes, without a list of paths.
  5. The audio is LIKELY packed in the sound engine's own kind of Vorbis, which needs a decoder with a licence that suits us. Not looked at.
- **The first look at it would be a count,** as with the images (§18.7): how many banks and pieces of audio there are, in which packing, how long, and for how many rows of the talk sheet the way comes out. Numbers alone, no sound, no line. A new question to the owner, when voices are taken up.

### 20.8 Up to the choice, and behind each answer (O267, K868, 2026-12-25)

With EldenNet speaking the game's talks (proposal 0018) the lines are needed before the talk's key is pressed: up to the next choice or the end, and
after a choice at once those of the branch taken. The trial of 20.6 does this now, on invented scripts as before (`test/next-lines` 2ef0d20a).

- **What it tells:** the lines up to the choice; the answers on the list, in its order, each with the number of its text; and behind each answer the lines up to the next choice or the
  end. One question gets all of it, so every branch can be made ready, or the likely one alone.
- **How it knows a choice:** some calls put the answers up one by one, and later a question asks which was chosen. A list begun after that question is another choice, so a talk that comes back to
  its list again and again is followed answer by answer and never without end. A question of yes or no is the same, but for its call, which names no answers.
- **An answer or a line that is there only under a condition** (a call that asks first): it is left out when the condition doesn't hold, and the run halts when it isn't known. So a branch
  is never told that the player can't see.
- **Which branch was taken** needs nothing new read in the game: the first line that the game starts after the choice says so (`talk_line`), since each branch begins at a line of its own. Where an answer
  leads to no line (a shop, "Leave" without a word), no line starts, and nothing is to be said.
- **From the first line to the passage:** in 102 of 102 cases in play the next line of a talk was the very next row of the talk sheet (Lodestar, 2026-12-25). So one call speaks a run of rows, as 20.2 (1) has
  it, and the script is needed for the first row and for where the talk stops or waits. The rows behind it come from the sheet, up to the first that is missing.
- **What it costs:** a run for each answer more. The limit on work holds for all of them together (20 million bytes of words, 170 ms at the most by 20.6); LIKELY a few milliseconds for a talk of the game's.
- **Checked:** 3,000 random scripts with lists in them, and 3.6 million inputs in the fuzz target. Behind each answer stands what was said before the choice, and fewer flags known still means fewer lines
  and never another one.

**When to ask.** As the Tarnished comes near, and again when a flag that the run asked has changed: `asks` and the flags read say which these are. After a choice the lines are there already.
*Later (2026-12-26):* and never with flags read after the talk began (20.14).

### 20.9 The count that 20.2 and 20.8 need (DataPiler's DP58)

Nothing of the run may be tried on the game's scripts before the calls and questions are known by their kinds. One job on the owner's PC tells them, from the talk scripts and the talk sheet. In numbers alone:

| What | Told as |
|---|---|
| Which kind of call speaks | For each kind of call: how many there are, and of how many the first number is a row of the talk sheet |
| Whether one call speaks a run of rows | How many calls lead to a run of 1, 2, 3 and more rows, and how many rows are left that no call leads to |
| Which kind of call puts an answer up, and which question asks for it | For each kind: how many, how often its second number is a text of the menus' table, and with which small numbers (up to 100) the question is compared |
| Which calls ask first | For the bank of such calls: how many kinds, and whether they have one number more than their like |
| What stands before a line | For each kind of question: in how many scripts it lies on the way to a line |
| How far the run gets | Its reasons to halt, counted over all scripts, with every flag clear, with every flag set, and with a few mixtures |
| **Whose rows are whose** (Lodestar's 40) | How many rows are spoken by more than one script, or by a script and an event; and for each talk of a character of EldenNet's, yes or no: its rows are its own |
| **The voice's place in a row** (Lodestar's 40) | For four fields of the sheet: how many rows have no number there, and whether it is the same rows |

No line's number and no text. The talk sheet comes through Smithbox, as every table does, so the job needs one run with Smithbox open; `en-0108` and the sheet's row 20032 go along with it.

*Later (2026-12-25):* allowed (DP58) and built: `talk_count` in the devkit, `count_talks` in DataPiler 0.2.72, job `en-0110`. What it does beyond the table, and what it leaves out:

- **Halts:** each script is run in seven ways: every flag clear, every flag set, four fixed mixtures, and every flag clear once more. Flags 6000 and 6001 keep one value in the first six, which is LIKELY what they are for; the
  seventh shows what that rule changes. Then the questions that hold most scripts up are answered one after the other, and the runs are followed on.
- **Rows spoken by a script and an event** aren't looked at: an event's lines are another reading. DP58 allows only the first half.
- **The sheet's row 20032** isn't asked: DP58 allows no number of a row, and it is worth no question of its own.
- **Whose rows are whose** has five answers for a talk: no script, no row, a row that somebody else's script speaks, one that only another talk of the same person speaks, and its own.

*Answered (2026-12-25, `en-0110`, game 2.7.2.0, 2 s):* 365 scripts on 36 maps, **all of them read**, with 64,944 calls of 102 kinds and 82 kinds of question.

- **What speaks (FACT):** one kind of call, the lead's. 314 scripts have it, 683 times; 4,635 of the 4,842 different numbers it names over the scripts are rows of the sheet, and no other kind comes near.
- **What offers an answer (FACT for the list):** the texts that the list's two calls name are the menus' (639 of 660 different ones and 27 of 27; under a condition 572 of 605 and 37 of 37), and what its question's answer is held against is an answer offered in 617 of 641 cases. The box with a question: 124
  of 147 texts, 16 of 17 answers.
- **A bank of calls that ask first** is there: the same kinds with one number more, the condition, in front (FACT).
- **Runs of rows:** 2,316, of which 362 are one row long, 1,888 two to nine and 66 longer. Two scripts name a row that they reckon from something unknown.
- **Whose rows:** 1,657 of 10,309 rows are named by no script, and 4,339 by more than one. Of the 137 talks of our 52 people 40 have rows wholly their own, 59 share some with another talk of the same person alone, 12 with somebody else's, 10 name no row, and for 16 there is no script of that number.
- **The sheet's four fields:** 10,300 rows have a number in each. So "has a voice's number" says nothing about whether there is a voice (21.4).
- **How far the run gets: not answered.** It stopped at the first wait of every script. The scripts begin by waiting a part of a second, and the run took a number with a part behind the point for one that isn't known. Time didn't pass in it either. Both are mended
  (`test/next-lines`, interface 18), and `en-0113` counts again. Two questions LIKELY tell the time: one the seconds in a state, one the game's steps, 30 to a second.

*Counted again (2026-12-25, `en-0113`, game 2.7.2.0): the run gets past the wait, and still to no line.* Of 365 scripts 305 stopped at something the run can't know, 58 wait for something to happen and 2 are over. The count didn't say what the something was: the reader told no cause for it. Read again with that in mind,
four things in the run could each stop nearly every script, and all four are mended (`test/voice-sample` fc24f035):

- **A machine keeps eight places for numbers,** and a script puts a number there to look at it later. The run forgot them at the end of each state. They now stay with the machine, over its branches, calls and states, and never reach another machine.
- **A machine that is still at work has no answer yet.** A script asks "is it done, with 0?" while it runs. The run took that for something unknown; it is a plain "no", and only a question for "anything but" holds.
- **Numbers reckoned from a clock** (two seconds more than at the start) stay clocks through plus, minus, times and divided by.
- **Conditions held against each other** count as 1 and 0 where both are known.

Everything unknown now tells its cause (a flag, a kind of question, a number handed in, a machine still at work), so the next count says what is left. It waits for the next run that is needed anyway (`en-0114`). Until then the game's next lines stay out of EldenNet's packages (K905).

*Counted a third time (2026-12-26, `en-0114`): nothing unknown is left in the way, and still no script says a line.* With no flag set 218 scripts wait, 143 come round to where they were, and 4 are over. None comes to where it asks for the talk's key, though 352 have that question. They stop
sooner, at questions that nearly all of them ask: 19 (336 scripts), 3 (306), 27 (283), 60 (144), 228 and 229 (47 each).

LIKELY the search is at fault and not the run. It changed one answer at a time, so two answers that lead on only together had no merit alone. For 27 it took the 1, after which 70 runs asked on, against 28 with the 0; but with the 0 a script may well wait at the key, and to wait there is right.
Now the answers of the questions that most of the stuck scripts ask are tried with one another, up to 4,000 at a time, and what counts first is coming to the key. For scripts that still stop, the count tells what is asked there: the kind of question, the number up to 100 that its answer is held against, and which way.
It runs in `en-0117`, within DP58's bounds.

*Counted a fourth time (2026-12-26, `en-0117`): still none, and the files can't say why.* Trying the answers together changed none of them, in none of the seven ways that the flags stood. What is asked where the scripts stay:

| Where | What is waited for | Scripts |
|---|---|---|
| The machine that was called last | a flag | 342 |
| | 27 to be 0 | 153 |
| | 3 to be 1 | 50 |
| The machine that called it | 19 to be 1 | 331 |
| | a flag | 176 |
| | 3 to be 1 | 135 |
| | 27 to be 1 | 131 |

- **27 is LIKELY 0 for somebody idle, not 1.** The caller leaves its work when 27 turns 1, and the machine that it goes to then waits for the 0. 19 has the same shape, and there the search took the 0. The leads take 0 for both.
- **What is left is LIKELY flags:** the ones that stand in a real game, which no fixed mixture hits for 365 scripts. No further count of the files is worth asking for. In play EldenNet gives the flags as they stand, so the trial that only logs answers it: how far the run gets, where it stays, and whether the line that the
  game says next is the one that it named.

*Later (2026-12-28): it was neither the flags nor the answers. Two bytes of the scripts' words were read wrong.* In the owner's game the run knew every flag that Kalé's talk asks for, 37 of them, and came round all the same, without a line and without asking for the
talk's key (prealpha.21, four roads). So "what is left is LIKELY flags" above is wrong. What was wrong:

- **0xb9 is how the called machine stands:** the number that it came back with, or that it is still at it. **0xba is only what stands for "still at it".** A script asks "is it done?" by holding the one against the other, and "did it come back with 1?" by holding 0xb9 against 1.
- **The reader took 0xb9 for a yes or no, "is it still at it", and 0xba for the number.** While a machine was at work, "is it done?" then came out as yes, and so did "did it come back with 1?". Every caller moved on in the step in which it had called, the machine that waits for the key was
  never looked at, and the script came round.
- **Where the reading comes from:** the first one was a lead like all the bytes' meanings, and four counts passed without one of them testing it. The right one is a lead from another project's notes (one fact, no code), and an invented talk in the frame of ER03 §2.1 bears it out: read the old way it comes round or
  breaks off, read the new way it comes to the key, and to its lines behind it. That the game's own do so is LIKELY until the next play.
- **What it changes besides:** the list of flags (DP52, DP54) was too careful and not wrong: what hangs on a called machine's answer was "either way" and now has its flags. The counts of `en-0110`, `en-0113`, `en-0114` and `en-0117` of where scripts stay hold for the wrong reading alone. The
  reading of lists (O285) went by the same two bytes.
- **Four questions more have an answer in the leads:** 14 (0, beside 19, 26 and 27 in the 352 scripts that ask for the key), 9 and 203 (0; held against 1 in the frame that 319 and 320 scripts share). 202 stays open: the run stops there and says so.

*Counted a fifth time (2026-12-28, `en-0124`, the mended reader): the scripts come to the key, and most of them back to it without a line.* 276 of the 365 come to where they ask for the talk's key, none before. With the key pressed 8 say a line; 7 stop at a choice;
263 come back to the key without a line where all flags are clear.

- **What it isn't:** an answer that the search missed while nothing happens (none changed when they were tried together), or a machine further out that takes the key away (none of those that wait asks for it).
- **What it doesn't say:** whether a step behind the key is still misread, or whether the flags suit nobody. The count sets them in seven ways, the same for every script. A talk that wants one flag set and three others clear meets that by luck alone. The last count but one was
  read as "LIKELY flags" and was a misreading, so neither is taken for granted now.
- **What the next count does** (`en-0125`; DataPiler's S142): for each such script it looks for the settings with which it speaks. A run tells of each branch behind the key what it would have wanted: flags, and answers to questions. These are tried, the fewest changed answers first,
  and the search goes on from each that leads to something new. On made-up talks it finds a line in just those that an exact solver finds one in.
- **How to read it:** where most scripts speak with other flags alone, the reading is right, and in play the flags are the true ones. Where many need the same answer changed, that question's lead is wrong, and the count names it. Where nothing brings a line, a step is
  misread, and the kinds of question and step on the way round say where to look.

*Counted a sixth time (2026-12-28, `en-0125`): nothing that was tried brings a line.* None of the 263 scripts speaks with other flags, and none with other answers too. 87 of them were tried to the end, 176 given up at the limit. On their way from the key back to it
they call a machine and switch the talk's camera, and set no flag. So a step behind the key, in the part that nearly all scripts share, is LIKELY misread.

- **What the next count does** (`en-0126`; DataPiler's S143): the reader draws a map of all ways through a script and shuts on it only what can't be for somebody near and well. It holds the runs against that map and finds the place nearest to a line that they come to.
  Of that place it counts how many steps are left, which question the way on asks and whether it held, which way was taken instead, what the machine called there had come back with, and the kinds of step done there. No place is told, and no order of steps.
- **How to read it:** where the way on wants the called machine to come back with one number and it came back with another, the misreading is in what that machine does. Where a machine further out took the run away, its question's lead is wrong. Where the way on was never
  looked at, the reader stops too early there. Where the count doesn't settle it, the order of the shared part's steps would: that is a new question to the owner.

*Counted a seventh time (2026-12-28, `en-0126`): the lines lie in parts that no call leads to.* In all 263 scripts the map with nothing shut on it has no way at all from where the runs come to a line. So what is missing isn't a condition: it is a way that the reader
doesn't know.

- **What it is (LIKELY):** a script may have numbered parts: machines that no other machine calls. The shared frame is handed a part's number. It asks whether the script has that part (question 203), begins it by its number (step 119), and waits until the part says that
  it is over (step 120, and question 202 for the one that was over last). The reader had an answer of its own for 203, "no", and so every talk passed its content by.
- **What bears it out:** step 119 and both questions stand in the same 320 scripts, once each. Step 120 stands 984 times in 302 scripts, each time with another number. With 203 answered "yes", 279 scripts went on to a place that asks 202 and nothing else.
- **The mend:** `TalkNow::parts` names the two steps and the two questions. A run lets a part go on beside the state that began it, and drops it with a machine further out. The map leads into the parts. The reading of what a list offers (O285) goes through them as well: it
  had the same fault, and would have found no entries, or too few, for whoever has the list in such a part.
- **What the next count shows** (`en-0127`; DataPiler's S144): how many scripts say a line behind the key now. Of the numbers that a step is given it also tells how many are those of a part of the same script: LIKELY all of step 120's, and some of step 119's.

*Counted an eighth time (2026-12-28, `en-0127`): it was the parts, and the lines come.* With the key pressed and every flag clear 126 scripts say a line, where 8 did. 95 come back to the key silent, where 263 did.

- **The parts are borne out (FACT for the counts):** of the 984 numbers that step 120 says are over, 983 are those of a machine of the same script that no call leads to, and step 119 is handed the numbers of 980 such machines.
- **The 95 that stay silent** LIKELY just want other flags: 73 say a line with other flags alone, 72 of them with a single one changed, and no answer had to be changed for any. So the leads for the questions hold. In play the flags are the true ones.
- **At a list or a question** 45 scripts stop, 35 of them after a line. Behind 29 of the 96 answers a line is said.
- **What is still wrong:** 50 scripts stop as "too long" with the key pressed, and 167 where somebody only stands near. LIKELY the parts pile up: one that is begun again while it is still out was put on top of itself, until the limit of 24 machines. An invented script does just that, and
  the work that the count took fits it.
- **The mend:** a machine has one part out at a time. The same one goes on where it is, another comes in the place of the first, and one that has said that it is over begins anew. A part goes on when a machine called beside it comes back, and is dropped with the one that began it. Every machine that is out takes its step before the
  first takes another, and time goes on for a part while the script goes round beside it. That a part is never put on top of itself is a lead, as how a script runs is: no count told how the game does it.
- **What the next count does** (`en-0128`; DataPiler's S145): it tells of a run that is too long what there was too much of: steps, lines, machines out at once, work or answers offered.
- **Counted (2026-12-28, `en-0128`, 0.2.82):** none is given up as too long any more, at the key or standing near. At the key 252 of 365 scripts come to it; 128 say a line, 45 stop at a list or a question (36 of them after a line) and 95 come back silent, 74 of which speak with other flags alone. 113 never come to the key, and the counts don't say why.

### 20.10 Who turns, and what is asked before it (DataPiler's DP60)

Somebody who is spoken to should turn to the player (O261). The count of 20.9 says that few scripts have a step of their own for it: the one that LIKELY turns a character to face somebody is in 18 scripts, 28 times. The one that LIKELY makes them look at somebody is in
nearly all, 316 of 365, with a condition. A third, LIKELY a plain request for an animation, is in 209 scripts, 841 times.

The owner allowed a list of such steps (DP60, "sure", 2026-12-25). `talk_named` in the devkit and `list_talk_steps` in DataPiler 0.2.73 tell for each step of a named kind: whose script it is, its first four numbers, and which kinds of question the script asked last before
it, on every way there. A kind that speaks, offers an answer or sets a flag is refused, and a number that is a row of the sheet or a text is held back. At most 500 rows; the job is `en-0113`.

*What it can't tell:* what the numbers mean. That an animation turns somebody is seen in play (Lodestar), and the list says who has it and when.

*Answered (2026-12-25, `en-0113`, 370 rows, none held back; 322 of 365 scripts have such a step):*

- **The step that turns a character is always towards the player (FACT):** in all 28 places, 18 scripts. In 17 it names no animation, in 11 it names one. Of our people Boc, the jar-bairn, Melina, Miriel and Rennala have it.
- **When it comes:** without an animation after an answer in the list (Boc, the jar-bairn, once Rennala), after the box with a question (once Rennala), or after a count (Miriel). With one, for a turn that belongs to a scene.
- **D turns another way (FACT for the script):** both his scripts ask for an angle and then play one of two animations, by the plain request for one. That is the turn that was seen in play. No other step that was listed has the angle's question before it, though 12 scripts ask it.
- **The step that makes somebody look** has only two forms, look at the player and stop looking, one of each in nearly every script. So the turned head of Varre and Kenneth Haight is what everybody has, and D's turn is the exception.
- **The plain request for an animation:** 46 of our 52 people have it, 575 of its 875 places. The numbers fall into four families, and in one of them, where D's two are, each number belongs to one or two people alone.
- **Not told:** what the angle or the count is held against, so which of D's two animations is for which side. DP60 doesn't cover it; DP61 does (20.12).

### 20.11 The reader's own process answers (2026-12-25)

`eldennet-devkit.exe` answers the question `Lines` of the messages' version 3 (`test/next-lines` bb68d0e7). Until now it said "unsupported".

- **Whose talk:** a talk by its number, or a body by its map with the entity's number, the character's row or both. The number is looked for on that map and in the larger squares over it, since some bodies of the open world stand in those. Where the row that is
  told isn't the body's, or two bodies fit, the answer is "unknown" and never a guess. A body without a talk is "silent".
- **Where its script lies** nothing says but the maps' binders of them, so the reader looks: first the body's own map, then its area's first number, the larger squares, and its area's other blocks, and only then every number that a map can have. What it finds
  on the way it remembers, and the script asked for last stays open. A talk that has no script, as 16 of our people's 137 have none, takes that whole look **once** in a session. By 15.12's times that is LIKELY three to five seconds of one thread on the owner's PC;
  a first look near the body LIKELY takes well under one.
- **What is told:** 20.8's run, as rows of the talk sheet: up to 32 lines, the reason why it ends there, and behind each of up to 16 answers the same. The rows that follow each of them come from the sheet, which the asker has.
- **What must be told to it:** the flags as they stand. The answer names those that the talk asks and that weren't told, up to 512, with those that held the run up always among them. Flags 6000 and 6001 aren't asked for (20.9).
- **What a question's number means** is in one place (`talk_leads`), for this and for the count. It holds what the game's own scripts have borne out or made LIKELY; `en-0114` settles more.
- **What is not told:** no word of a line, and nothing goes into a file or a log.
- **Checked** on invented maps and scripts, on Linux and in the Windows build, with a fuzz target of its own (732,000 inputs) that holds each answer to the messages' own rules. On the game's scripts nothing is proved before `en-0114` (`en-0113`'s run stopped too early, 20.9).

### 20.12 What is asked just before a turn (DataPiler's DP61, 2026-12-25)

The owner allowed it ("Allow turn questions", 2026-12-25). `talk_ways` in the devkit and `list_talk_ways` in DataPiler 0.2.74 tell, for a step of a named kind in the scripts of the job's people, what the script asks **last** before it. The same goes, in whoever's script,
for the steps that come right after one of up to three named kinds of question. The job is `en-0114`.

- **"Last"** is the nearest state of the script that asks anything, on each way back from the step, also out of the machine that the step is in. Each way is told once, with how many scripts have it alike.
- **For each question:** its kind; whether the answer is to be the same, another, above or below; and the number, in thousandths where it has a part behind the point. Where the script asks for the opposite, it is turned round, so "not above 90" is told as "at
  most 90". Where the words have an "or", each question in them says so.
- **Which way a question counts:** it belongs to the way itself, to one that was tried first and not taken, or to the step alone. Without the second a script that tries "in front" first and then "to the left" would look like one that asks for the left alone.
- **Also told:** the flags on that stretch, at most eight (with more, only how many), and whether a line is spoken between those questions and the step.
- **Held back:** a number that is a row of the talk sheet or a text of the menus, but for 0 and 1. With these a script asks for a no or a yes, and nearly every answer would be lost with them.
- **What it can't tell:** from which side the game counts an angle. That takes one look at D in play, with the number beside it.

*Answered (2026-12-26, `en-0114`).* The numbers are the scripts' and not yet play's:

- **The turn itself** (towards the player) comes right after the answers' list has given its 1, and with a line, for Boc and the bairn. Then the script waits until the turn is done (107 is 1) and a step has passed (102 above 1), and only then plays its animation. So "turn, wait for its end, then play" is the game's own order.
  **Later (2026-12-26, Lodestar 49):** seen in play, the step without an animation turned neither Miriel nor Rennala nor Boc, so what it does there isn't known (y1.155).
- **An angle to the player decides an animation** for four of ours, in degrees LIKELY from 0 to 180 without a side: D below 120 one, else another; Alexander below 110; Fia below 90, with two of her flags; Seluvis below 15, and farther than 1 m.
- **The rest hang on something else:** Miriel's on a counter, Rennala's on the list's 2 (and not 1), Ranni's look on a flag.

### 20.13 What the trial in play tells (2026-12-26, `test/talk-stays`, messages version 7)

The files can't say whether P1 works (20.9), so the first package with it only logs. For that the answer to `lines` tells more where a run stays (`waits`, `round`), and stops at less:

- **`stays`:** what is asked there. For each: whether it is asked by a part of the script that waits for the one it called, the question's kind, how its answer is held (the same, not, above, below ...), the number if it is a whole one up to 100, and how often. Of flags it says how many there are, never which. At most 32.
  It is for the log, so there is no line's number in it either.
- **Idle answers** for the nine questions that more than one script asks before the talk's key: 0, 19, 26, 27, 52, 60, 205, 228 and 229, all 0. LIKELY right, by the scripts' own shape for 19 and 27. Seven more are asked by one script each; there the run stops and names the question. An asker that knows better says so in `known`.
- **Settled (K953, ESQ29):** it goes into the next package after prealpha.12, logging only, with `debug.game_talk` on. Engine Support writes the log's lines, as numbers alone, and never a flag's.
- **What to look for in the log,** for each talk that the player opens: how far the run got (`why`), what it waited for, how many flags it needed, and, on Engine's side, whether the line that the game said next is the first one that the run had named, another of them or none. Only that last answer proves the run right.

### 20.14 After an answer (2026-12-26, `test/talk-flags`)

Read from the script to the page, over the seam between the reader and the game's side, before the owner's first try. Two things would have gone wrong after the player's first answer in a talk. No test had them, since no
invented talk set a flag that it asks itself.

| What was wrong | What would have come of it | Now |
|---|---|---|
| The reader handed back the lines from the talk's beginning, and whoever asks takes them for those behind the answer | The log's `said` would have counted a right run as a wrong one. A line that is said twice in a talk would have been looked for at its first place, and a talk of more than 32 lines would have ended there | The lines behind the last answer alone |
| The game's side read the flags anew after each answer, while the run goes from the talk's beginning | A greeting sets that the two have met. So the second run would have been the talk of somebody who comes again: another road, LIKELY without that choice, and the rest of the talk left as the game made it | The flags as the talk began |

- **A run that doesn't come to the choice that was answered says so:** `elsewhere`, and no line. The first log tells by this word whether a road was lost, and not only that nothing was named.
- **A flag that changes before the talk.** While the game offers the talk, and so none runs, the flags are looked at every three seconds. Where one has changed the lines are asked for anew. Where what comes now can't be told, the lines
  from before go.
- **A list of answers that another takes the place of before anything is asked** was counted as a choice, so the player's first answer went to the second list. It isn't counted now.
- **A line whose number is reckoned from the answer** was left out behind it, since the run without an answer had come to that line already, without its number. It stands behind the answer now. The fuzz target found it. LIKELY no script of
  the game's does so: only two of 365 name a row that they reckon from something unknown (20.9).
- **What stays open:** a flag that an event sets in the middle of a talk, in answer to it. The run doesn't know of it and waits there, so the lines from there on are the game's own.
- **No line of the game's could have been hidden wrongly by either:** only a line that the game says and a version tells is ever hidden (0018 §3).

## 21. A character's own recordings, for their voice (V5; O260, K864, 2026-12-25)

What V5 has to give is a plain recording of 3 to 30 s in one voice, with its words where they are known (K870). This is the answer on paper: from public sources and a trial on
open data, with nothing of the game read for it. **It can be done, with open code under licences that we can take.** Four things are left for the count in 21.4.

### 21.1 The decoder and its licence

| What | Licence, as read in its own files | Use |
|---|---|---|
| libvorbis 1.3.7 and libogg 1.3.5 (Xiph) | BSD, three clauses | **The decoder, recommended** |
| ww2ogg (Adam Gashlin) | BSD, three clauses, with Xiph's notice | Facts on how the sound engine's packing differs from plain Vorbis; credited, whether or not a line of it is taken |
| vgmstream | ISC's text, with notices of several authors | The same facts, for a check |
| The tool of ER03 §4 with terms against AI | "MIT NON-AI" | **None.** Not opened |

No clause about AI or machine learning stands in the first three. All were read in published packages, without building or running them.

**The catch, and why it is none.** The engine's Vorbis leaves out the code books, a table of 598 entries, and names them by number. Both open tools carry that table, and one says that it was "extracted from Wwise SDK": so
their licences don't cover it. But a comparison entry by entry, with an unpacker of our own, shows what it is:

- all 598 entries of the newer table have the very values of libvorbis's own code books;
- and they stand in the order of three of libvorbis's source files: 97 books, then 219, then 282.

So our build makes the table from Xiph's source, by the order in the files, and we carry nothing of the sound engine's. libvorbis even has the function that writes such a book into a stream's head. (The older table has 32 of 598 that
differ. It belongs to older versions of the engine, and LIKELY isn't needed: the game's is 2019.2, ER03 §4.)

### 21.2 From a character to a recording

1. **The talk sheet:** a row has the text's and the voice's number (20.7). Which rows are a character's comes from their talks' scripts (20.9), so V5 and the game's lines share that step.
2. **The bank:** the hash of the sound's name leads to an event, that to an action, that to a sound, that to a recording's number. These are four short kinds of entry; all others are passed over by their length.
3. **The recording:** inside the bank, or in a file of its own whose name is made of its number. A bank may hold just the first part of one that has a file; then the file is the one to read.
4. **Its head** tells the packing, the rate, the channels and the length, so a recording is chosen by length without being decoded.
5. **To plain sound:** the stream's head is built anew, each packet gets back the few bits left out, and libvorbis does the rest. Handed over as 16-bit sound in memory.

**What goes with it:** the line's text from the player's own text table, by the same row. Whether the text in the player's language fits an English recording is for V6: only an English text is its transcript.

### 21.3 Bounds

- **In memory only** (K864): no sound in a file, a log, a report or a download, and none leaving the PC but to the player's own voice server, as `09-voices.md` §6.5 has it. A rule of ours, so nothing of the devkit's pages plays or saves one.
  *Later (2026-12-25, O270):* the samples in use are kept in EldenNet's own folder in the game's, with a button that deletes them, and
  the page Voice samples may play one at the player's press. Everything else of this bound stands.
- **Input is hostile, as everywhere:** a bank of at most 256 MiB, a recording of at most 60 s and 8 MiB, at most 100,000 entries a bank, and a limit on work. The bank, the head and the packets each get a fuzz target and invented files; the decoder runs under the sanitizers with ours.
- **Where it runs** is Engine's to say. The reader's library, so that the game's own process needn't hold a decoder, is what I'd recommend.

### 21.4 What the count has to tell (DataPiler's DP59)

| What | Told as |
|---|---|
| Banks and recordings | How many, by the archive and by the bank's version |
| The packing | How many recordings by each packing's number, rate and channels |
| Whether 21.1 holds for the game | Of up to 200 recordings spread evenly: how many have a head that reads to its last bit with the 598 books, and packets that follow one another to the very end. Our own code, no decoder and no sound |
| Lengths | How many under 3 s, 3 to 5, 5 to 15, 15 to 30, over 30 |
| The way from a line | Of the talk sheet's rows: how many find an event, a recording, a file |
| **Whether each character has enough** | For each of EldenNet's characters: the number of recordings of 5 to 15 s, as "none", "1 to 4", "5 or more" |

*Later (2026-12-25):* allowed (DP59) and built: `sound_bank`, `recording` and `voice_count` in the devkit, `count_voices` in DataPiler 0.2.72, job `en-0111`. A
recording counts as whole when its set-up is read to the last bit with book numbers below 598 and its packets follow one another to the very end. Whether the books' values are the right ones only the decoder's slice shows.

*Answered (2026-12-25, `en-0111`, game 2.7.2.0, 4 s):*

- **Banks:** 74, all of version 135 and all read, 57 in the game's own archive for sound and 17 in the additions'. 50,552 entries, 18,464 events and 11,577 sounds lead to **10,059 recordings**: 597 lie in a bank, 357 begin in one and go on in a file, and 9,105 are files. 234 aren't in
  any place the reader knows.
- **Packing:** Vorbis, every one. 9,427 have one channel at 48 kHz, 349 one at 44.1 kHz, 49 two.
- **21.1 holds:** 200 of 200 recordings, spread evenly, have a set-up that reads to its last bit with the 598 books, and packets that go to the very end.
- **Lengths:** 3,233 under 3 s, 4,048 of 3 to 5, 2,537 of 5 to 15, 7 longer.
- **From a line:** 10,308 rows name a voice, 7,374 find an event and 7,347 (71 %) a recording that reads. LIKELY the others were never recorded.
- **Whether each character has enough:** 45 of the 52 have five or more of 5 to 15 s, goldmask one to four. Azur, ensha, lusat, therolina, twin_maidens and vyke speak no row of the sheet in a script of their own, so for them there is none by this way.

Numbers alone: no recording, no recording's number, no line. After it V5 is LIKELY two slices: the banks and the way, then the decoder. The second needs Engine's yes for two libraries more (`THIRD_PARTY.md`).

### 21.5 Engine's answers (K878, K887, 2026-12-25)

1. **libvorbis 1.3.7 and libogg 1.3.5: yes** (both BSD-3), pinned by SHA-256, with their licences in `THIRD_PARTY.md` and on the package's page, and the code books made from Xiph's own source as 21.1 has it.
2. **Where it runs:** in the reader's child process, never in the game's.
3. **What the child is asked:** a character and the seconds wanted. The answer is 16-bit sound of one channel and its rate, 6 to 10 s, from one recording or several of the same person with a short pause between, and the words said when the table of texts is English; "none" when there is none.
   The order is the same each time: calm lines first if anything tells them, else those nearest to 8 s.
4. **The bounds of 21.3 stand.** A copy that is kept, with a button to delete it, is Engine's and later.
5. **Order:** the count, the banks and the way on invented banks, the decoder.

### 21.6 Built: two questions to the reader's own process (2026-12-25)

`test/voice-sample` a8d65846, 9b87d3cd and fc24f035; the messages' version 4.

- **Why two questions.** From a person's lines to their recordings the reader needs the talk sheet, 10,309 rows, which only the game holds in memory. Which of them are the person's stands in the talk scripts, which only the reader opens. So EldenNet asks for the
  **rows** of a person's talks first, as runs (a first row and how many could follow), reads the voice's numbers of those rows in the game, and asks for the **voice** with them. No table is copied whole, and one message stays under 128 KiB.
- **What the voice's answer holds:** 16-bit sound of one channel at the recording's own rate, 6 to 10 s, from one recording or several with 0.35 s between; which rows it was made of, and of each whether the recording surely has the row's words (its voice has no other recording); and
  how many other choices there are, so a second sample can be asked for (`nth`).
- **Whose rows:** those that the person's talks name, and those that follow each without a gap, up to the first that another speaker's talk names.
- **The choice is the same each time:** one recording between 6 and 10 s, the nearest to 8 first, before several put together.
- **The decoder** (libogg 1.3.5, libvorbis 1.3.7, the code books made from Xiph's own source) is in `eldennet-devkit.exe` alone, compiled unmodified, its own warnings off. Its licences go with the package.
- **Checked** on invented banks with recordings that the tests encode themselves; the parser and the decoder each have a fuzz target. How a sample sounds, and whether calm lines come first, shows in the game alone.
- *Later (2026-12-26):* both questions are gone with the messages' version 7, and the choice of a sample with them: nobody asked them any more (K953, ESQ29). Everybody's voices come from the texts and the banks alone (21.7), and which recording is used is EldenNet's choice or the player's. The decoder stays.

### 21.7 Everybody's recordings, for the Voice page (O270; K919, K925, K926, 2026-12-25)

The owner wants a tab Voice samples on the Voice page: everybody who speaks, by the character's number and name; each recording with its words and its length; the one in use marked, another chosen by a click; and one chosen by itself, longer than 3 s and shorter than 10.
`test/turn-questions` f0cddbdf5; the messages' version 5, and version 6 since 21.9.

**Three questions to the reader's own process**, which holds what it has worked out for as long as it runs:

- **`speakers`: who has recordings.** For each speaker a key, how many recordings there are, how many of them longer than 3 s and shorter than 10, the rows of the table of characters and the talks of their bodies (up to 64 of each); and how many banks and maps couldn't be read.
- **`says`: what one of them says.** Up to 100 recordings at a time: the voice's number, which of its recordings, the length in milliseconds from the recording's head, whether the words are surely this recording's (the voice has no other), and the words, from the English texts.
- **`sound`: one recording,** 16 bit, one channel, at its own rate, in pieces of up to 480,000 samples.

The order is the same each time. Nothing is written: the samples in use are kept by EldenNet's own side, in its folder, as the owner's words allow (O270). The rest of 21.3 stands.

**How the reader knows it, without the talk sheet.** Both are leads, and LIKELY:

1. **A line's voice has its text's number.** The sheet has 9,216 rows with a voice, and 9,490 with a number of the talk texts (Lodestar's 44). The banks have 18,464 events, LIKELY one that plays and one that stops for each voice, which makes 9,232.
2. **A line's number begins as its speaker's talks do:** 326 of 326001110. That is the key, and the bodies on the maps tell whose rows it is.

A number counts only where the banks have a voice of its name, and a body only where its talk's beginning has recordings, so a wrong lead leaves somebody out or without a name rather than giving them another's words.

**Where it can't tell, as it stands:**

- **Four pairs of ours share a key:** Seluvis and Pidia (307), Irina and Hyetta (310), Yura and Shabriri (318), D and Devin (319). They are shown together, each recording with the bodies whose script says it since version 6 (21.9). **No digit more parts them** (en-0116, below): Pidia's talks begin 3071 and Devin's 3192, but none of their lines does. What parts these two pairs is whose script says a line. Nothing parts the other two: Irina and Hyetta both have the talk 310006000, Yura and Shabriri both 318006000.
- **Melina** has no body on a map, and her talk's number is 1000. Since version 6 that talk is among those of her key, by the lines that its script says (21.9).
  *Later (2026-12-26, y1.180): wrong. 1000 is the talk of the sites of grace. Hers is LIKELY 3000, in the same file of no map, and the key her talk code, 100.*
  *Later (2026-12-26):* it wasn't, up to prealpha.13, so she had none there. Her talk is in the one file of talks that belongs to no map (found with DataPiler, 17), and the reader's `TalkScripts` went through the maps' files alone. The count of 21.10 had been given that file by DataPiler, which is why it told her 41 lines.
  Engine found it in the owner's log and mended it (`every_talks_file`, K1030): that file is now read beside the maps', with a talk in such a file in both tests.
- **Several recordings of one voice** share the words, and none is sure. Engine takes one of these only when a person has none that is sure, and sends no words with it (K926).

**What settles it: a count on the owner's PC** (DataPiler's DP62, asked on 2026-12-25; job en-0116). `en_dk_count_speakers` tells, as counts alone, how many of the talk sheet's voices the texts find, how many of each character's lines begin as their talks do, and how long each part takes. After it
Melina is tied by the lines that her script says, and the two questions of version 4 (21.6) go. It has run: 21.8.

**Time,** LIKELY 10 to 20 s for the first question, once: about 4 s for the banks and the heads (en-0111), and every map's placements in one thread. EldenNet keeps the answer by the game's version.

### 21.8 What the count told, and why the expansion's voices are missing (DataPiler's DP62 and DP63, 2026-12-26)

`en-0116`, on the owner's PC, game 2.7.2.0, in 4.8 s: 1.3 s for the recordings' heads, 0.4 s for the maps.

- **Both leads hold.** The talk sheet's row has the same number for its text and its voice in 9,977 of 10,307 cases. Of the sheet's 9,794 voices 6,924 have a recording, and the texts lead to 6,796 of these. For 45 of the 46 of our people who have recordings, every line begins as their talks do.
- **60 speakers with 7,126 recordings,** 4,948 of them longer than 3 s and shorter than 10. 51 of the 60 stand on a map.
- **No recording of theirs:** azur, ensha, lusat, therolina, the twin maidens and vyke. The page says so (K942).
- **Melina** has 60 voices with one beginning in common, which isn't her talk's. So she gets the key that her own script's lines begin with, as anybody would whose talk has no body on a map (K942).
  *Later (2026-12-26, y1.180): the 41 of en-0117 are what the graces' talk says, and nobody asked for hers. Whoever has no body is found by the speaker whose key is their talk code.*
- **Whose script says a line** parts Seluvis from Pidia and D from Devin. Each recording is to come with the talks that say it, where that can be told, and one without any stays with everybody of its key (K942). In 8,885 rows a voice is ten times the number of its row, so a script leads to
  the voices of its own lines.
- **The expansion's voices aren't found:** 60 of its 1,790 numbers with a text, against 7,090 of 8,287 of the game itself. The recordings are there: 17 banks in the additions' archive with 1,651 that can be read (en-0111).

**Why, and how the reader finds out.** A bank keeps no name of a sound, only a number made from the name's letters. The reader makes that number from a beginning, "Play_v", and the voice's nine digits. The expansion's sounds are LIKELY named another way, and guessing one name a run would cost the owner a run each. But
that number can be taken back letter by letter: with a voice's digits taken off, the beginning that the names have in common shows itself as the one value that many pairs of a voice and a sound agree upon, while chance leaves three or four agreeing. `voice_names` in the devkit does so for 28 ways in which a voice's
digits may stand in the name, and looks for a different ending likewise.

`count_speakers` tells the counts of it (DP63, allowed by the owner on 2026-12-26; job `en-0117`): how many digits the numbers without a voice have, in which archive the recordings lie that no number leads to, how a row's number stands to its voice's, and for each way how many agree and how many the second best has. Neither
a letter nor a number of a sound is told. The way that is found is built into the reader after that, not before.

The same count says whether the scripts alone tell whose a line is, for the reader has no talk sheet: a script names a row, that row and those that follow it without a gap up to the next named one are its talk's, and the voice is ten times the row's number. It counts how many recordings get no talk, one or several, how often the sheet
agrees, and for each of our people how many are theirs and begin as their talks do, Melina's among them.

### 21.9 Whose line it is, in the answers (the messages' version 6; QY200, K944, ESQ28, 2026-12-26)

`test/whose-line` d46d19bd2. Two things change; no question does.

- **Each recording in `says` has `rows`:** those of the table of characters whose bodies on the maps have a talk whose script says the line. Rising, 64 at most, and empty when no script is known to say it, when the talk that does has no body, or when there are more than 64.
- **The talks in `speakers` take in those that no body has,** and a body whose talk begins like nobody's voices is somebody's too: both go to the speaker whose voices the script says the most of. So talk 1000 stands among those of Melina's key. *(Later, y1.180: not known whose key it is.)*

`unread` now counts the talks and the binders of talks that couldn't be read too: a line may then have fewer rows than it should.

**What EldenNet does with it** (Engine, K944): a recording with a row of one of ours belongs to them alone, and one without any stays with everybody of its key. "EldenNet isn't sure" is shown only where a key has two of ours and the recording has no row. A speaker is matched by the talks too, where the
content's identity file names one.

**It rests on a third lead,** beside the two of 21.7, and it holds (21.10): a script names a row, that row and those that follow it without a gap are its talk's, and a voice is ten times its row's number (8,885 of 10,307). A line for which this fails has no rows, and never another's.

### 21.10 The expansion's voices, and whose line it is, counted (DataPiler's DP63; job `en-0117`, 2026-12-26)

On the owner's PC, game 2.7.2.0. `test/expansion-voices` cb6687bb0.

- **The expansion's numbers have ten digits,** 1,724 of its 1,790 with words, and the reader looked for them under the name of the nine-digit ones. Of 513 of them held against the 1,947 sounds that no number led to, **471 agree upon one beginning of the name,** and 139 upon the next. So LIKELY some 1,590 of them have a
  recording. In the talk sheet it is 286 of 513, which is what its share of such numbers makes.
- **The beginning's letters aren't known, and needn't be.** The reader finds its hash in the player's own files, once in each process, from the numbers of the talk texts that have words (`VoiceBanks::learn`). Nothing of it stands in our code. LIKELY a tenth of a second.
- **When it learns nothing:** from fewer than ten numbers; when fewer than half of them get a sound; or when another beginning does nearly as well. The last matters: where every line has a neighbour, a wrong beginning leads each line to its neighbour's sound, and gets as many. The game's lines have gaps enough (471 to 139).
- **The speaker's key** is the number without its last six digits, here four digits long. Its bodies' talks begin otherwise (401 to 460), so it is the scripts that tie them to it (21.9). That part no count has seen: LIKELY.
  *Later (2026-12-26):* prealpha.12 told 96 speakers in the owner's game, none of them unread, where `en-0116` had 60 without the expansion's names. So the reader found that name by itself there (FACT for the counts, LIKELY for the 36 being the expansion's).
  *Later (2026-12-26, K1030):* its log line `samples_found` had 100 speakers and 9,405 recordings, for it counts a key twice where two of ours share it: 96 and the four pairs of 21.7. Those pairs' lines are some 630 (21.10), so LIKELY some 8,770 are different ones: `en-0116`'s 7,126 and some 1,650 of the expansion, where
  its 17 banks have 1,651 that can be read (en-0111). 45 of ours had a voice where the talk sheet gives 46: LIKELY Melina is the one that lacks (21.7).
- **Whose line it is, by the scripts,** agrees with the talk sheet in 12,970 of 13,210 pairs of a talk and a voice, and leaves out 349. Of 7,238 voices with a recording 1,105 have no script that is known to say them.
- **Seluvis has 155 lines and Pidia 25, D 126 and Devin 36, and none of these is the other's too.** Melina has 41 of her 60.
- **Irina and Hyetta have the same 154 lines,** and Yura and Shabriri LIKELY too (137 and 135, all of Shabriri's another talk's as well). No file tells them apart, so they stay with both.

### 21.11 Voices whose text has another number (`test/script-voices` 2caf41d3, 2026-12-26)

The reader looks up the numbers of the talk texts alone, for it reads no talk sheet. Of the sheet's 6,924 voices with a recording that finds 6,796 (en-0116). The other 128 have a number
that no text has. Now it also asks the banks for ten times each row that a talk script names, and the rows behind it up to a gap (`numbered_voices`). How many of the 128 that gives isn't
known: what no script names stays out.

- **Their words aren't known to the reader.** Such a recording goes out without words and as not `sure`, so EldenNet picks one with its words before it.
- No question and no version changes.

### 21.12 Sounds that nobody hears (DataPiler's DP65; `test/silent-count`, 2026-12-26)

Proposal 0018 wants one person's recorded voice silent while they say the line in their own words. A line lasts as long as its sound (Lodestar's package 67, y1.188), so a line
can be held up without its voice only by a sound that is there, is silent and is long enough. The count asks whether the game has such sounds. It is built and waits for the
owner's yes and for the next run they make anyway.

| What | Told as |
|---|---|
| Sounds that are made as they play | How many by the number of what makes them, by how many bytes it is told and by length in six steps |
| Recordings | How many by bytes a second, largest packet and length, each in steps |
| Silent ones of both | How many of any length told, and of 3, 5, 15 and 30 s or more |
| Of use? | For each of these: in how many banks an event plays one, and how many rows of the talk sheet lead there. For the silent ones also how many of EldenNet's people have one in a bank with a voice of theirs, and whether the one bank that goes by no number has one: LIKELY that one is loaded everywhere, so its sounds would do for everybody |

- **Nothing is decoded.** A recording's head tells its bytes and its largest packet, and libvorbis packs a stretch without any sound in packets of one byte (tried with its own
  encoder: 141 bytes a second at 48 kHz, against 4,500 and more as soon as there is a faint noise). A recording counts as silent when no packet of it is above 4 bytes.
- **A lead, not a fact:** that the maker with the number 101 makes silence, and that its first setting is the length. Sounds of 101 whose lengths make sense would bear it out.
- **Why the rows matter.** The game finds a sound by a name made of the row's number for a voice, and the banks hold only that name's sum. A silent sound that some row leads to
  has a number that can be put into another row. One that no row leads to has none that we know.
- **What it wouldn't settle:** whether that sound's bank is loaded where the speaker stands. LIKELY only the speaker's own is and the one that goes by no number, hence the count by people and by that one. In play the reader would
  look in the bank of the one who speaks, and hand over a number or say that there is none.
- If there is none, what is left is the voices' loudness (Lodestar's first way), which quietens everybody who speaks just then.

**Counted (job `en-0120`, DataPiler 0.2.77, game 2.7.2.0, 2026-12-27).** There are such sounds, few and short of a quarter of a minute.

| Silent sounds | Sounds | In banks | Rows of the talk sheet that lead there |
|---|---|---|---|
| Under 3 s | 69 | 1 | 0 |
| 3 to 5 s | 1 | 1 | 19 |
| 5 to 15 s | 2 | 2, one of them the one that goes by no number | 9 |
| Longer | 0 | | |

- **All 72 sounds without a recording come from the maker 101**, each with 12 bytes of settings in an entry of its own, and every first setting reads as a length that makes
  sense. So the lead above stands well (LIKELY still, until one is played), and there is no maker of tones.
- **No recording is silent, or nearly:** all 9,825 with a head hold more than 4,000 bytes a second and a largest packet above 128 bytes.
- **How far 5 to 15 s reaches.** 7,281 of the 9,825 recordings (74%) last under 5 s, 2,537 last 5 to 15 s and 7 longer. The exact length of the two isn't in the count; the
  reader sees it on the PC.
- **The one that matters lies in the bank that goes by no number,** as that one is LIKELY loaded everywhere. Of 52 people asked about, 5 have a voice in one of the two banks.
- **Not told:** whether any of the 9 rows leads to that very one, as they are counted for both together. Without a row its number isn't known, but any number whose name has the
  same sum would do as well for the game, and those can be tried out.
- **Next** is a trial in the game: a line of somebody far from both banks' people, with that number for its voice. It stands unheard for as long as the sound lasts, or it is
  passed over at once, and then that bank isn't there.

### 21.13 A silent sound's number, handed over (`test/silent-voice`, the messages' version 13, 2026-12-27)

Lodestar's next trial puts such a number into one person's rows and looks how long the line stands. The takeover would ask the same (proposal 0018).

| | |
|---|---|
| Asked | `silence`: any voice of that person's, as their row of the talk sheet has it |
| Told | At most 8 voices to stand there instead: the number, how long it lasts in ms, and `own` (it lies in a bank that the asked voice plays from) or `common` (in the one that goes by no number). The longest first, own before common at the same length, each length once of either. None when there is none |

- **What counts as silent:** an event all of whose sounds come from the maker 101, each with a length that is told. One that also plays a recording, something that isn't in its bank, or more than the reader follows, doesn't count.
  Nor does one with an entry on its way that couldn't be read, or that plays a group of a bank where a sound or a group
  couldn't (Engine Support's find, y1.195; the game's banks have no such entry today). Of
  several sounds the shortest is told. None is longer than a minute, so that no line can hang.
- **The number.** An event has only its name's sum in the bank. The sum can be undone letter by letter, so the reader goes from both ends of the nine digits to the middle and has the number in some ms. The game goes by the sum alone,
  so a number that has it by chance does as well: about every fourth sum has a second one. A number that a text has goes first, then the lowest. So the rows aren't needed any more, and that answers the open point of §21.12.
- **For the sounds of the expansion's own names** the same with ten digits behind their beginning (§21.10).
- **Both columns take the same number,** the man's and the woman's: in 10,235 of 10,308 rows they are the same anyway.
- **The number is for the player's running game alone:** in memory, in no log, no report and no file. A log may have the length and own or common.
- **Seen in play (Lodestar 62, its package 69; one person, three lines):** the common bank is there. A line whose voice leads to one of its silent sounds isn't heard, nothing else sounds, none is skipped, and
  it stands as long as the sound lasts, within 0.07 s (y1.205). As both sounds lay in the common bank, they LIKELY do for everybody.
- **Still open:** whether 5 to 15 s are enough for the words that stand there instead.

## 22. The marks of the great fights at work (K853.6, 2026-12-25)

`leads/great-marks.json` has 44 fights with a mark of the game's own: `began` for 43, `turned` for 27 (y1.134). Seen in play: Margit's two. The rest stand in the scripts alone.

### 22.1 Which of them is worth having

- **`began`: no.** A fight's begin is known from its health bars, and 42 of the 43 great foes of `foes.toml` have a bar. The one without has no mark either. So it stays a lead, and nothing reads it.
- **`turned`: yes.** Nothing in EldenNet knows today that a fight has passed its middle, and it is the moment that a player remembers. 27 fights have the mark, 21 of them fights with a foe of `foes.toml`.

### 22.2 What changes for the player

1. **A moment for a line.** As the foe turns, one who fights beside the Tarnished may say something, as at `foe_healed` or `struck_hard`: a trigger more, `foe_turned`. The game's own foes often speak just then, so it waits for a scripted line to end, as all such lines do.
2. **A fact for the rest of the fight:** "the fight has turned". Lines asked later know it, a foe's own too.
3. **What is remembered of a lost fight.** Whether the Tarnished fell before the turn or after it. Four lines in `foes.toml` tell of the middle ("Midway he ...") and are shown only when the foe has fallen; with the mark, that sentence could stand there after a loss as well. Lore's to say.

### 22.3 Where the numbers live, and what reads them

- **In the flags' catalogue,** as entries of a group of their own, `turn.` and the name that its `boss.` entry has. So they go through the reader, the step watch and `verified` as every flag does, and Engine's code gets no number.
- **The core** reads them where it reads the falls today (`Core::note_moves`) and tells Augur, whose fight on hand gets the mark. The end of a fight carries it to the store.
- **Cost:** 27 numbers beside 275. To be measured with the reader's budget before it is merged.

### 22.4 How it fails

Quietly: without the mark everything is as today. It counts only when all of these hold:

- it was seen to rise, in play, from clear to set, and not found set at a load;
- a fight is on, its bar names this very foe or none that we know, and the foe's fall isn't set;
- it is the first time in this fight.

**While a mark isn't confirmed, a line says that the fight has turned, and never how.** What happens in the turn comes from Lore's words alone, once play has shown the mark. The log tells each rise by our own name and whether a fight was on, so
the owner's ordinary play confirms them one after another, with no run made for it.

**Asked of Engine:** whether `turned` alone is right, and when. The numbers and the tests can be mine; `foe_turned` is Engine's and Lore's.

### 22.5 Built: the 27 entries (K875; `test/turned`, 2026-12-26)

- **`turned` alone, and seen to rise in play only** (Engine's K875.3). The group `turn.` stands at the end of the flags' catalogue, each entry named like its foe's `boss.` entry and with the same spoiler level. Margit's is verified (round 51), the other 26 are leads.
- **They are of the kind `state`,** for the game takes the mark back before the next try. The step watch therefore tells each one's first rise in a journey, by its number, and that is the evidence: beside the log's lines of the fight it needs no code of its own.
- **What a turn changes today: nothing** that a player sees. No stage and no lore asks for it. `foe_turned` can read it as the falls are read, from clear to set in play.
- **What it costs the reader:** the list goes from 68 groups to 89, and a reading with the flags from 267 copies to 309. The first after a load goes from 1,041 to 1,319, or 1,527 with 48 characters near, of the 4,096 there are (`tests/seam`, a tree as large as the game's). The test keeps half of them free, so there is room for some 40 more groups.

## 23. EldenNet's own texts against the game's, on the Devkit page (2026-12-26, `test/own-words`)

MEM §5.6 asks that no text of ours repeats the game's wording. `devkit words` checks that (WHY§1912), but it is a command that wants a folder of ours beside the game's files, and it had never seen the real game. Now the dashboard's reader makes the same comparison, so the
owner opens a page that they open anyway, and no package is made for it.

- **What is compared.** All of the content that ships (`content/eldenring`: every `.toml`, `.md` and `.j2` but its README, 336 files and some 246,000 words) with every English text of the newest layer's two files, menus and items. **The content is built into
  `eldennet-devkit.exe`,** 1.7 MB of it: the reader still opens no file but the game's, and nothing has to go through the pipe. So the page speaks of the content of its own build, never of what the player has changed.
- **When.** Once a visit, after the self-test is answered, for the player waits for that one. The reader answers one question after another. For an invented game of the real one's size (130,000 texts, 20 MB) it takes 0.4 s and 145 MB; the player's own unpacker comes on top.
  The dashboard waits for a minute.
- **What is told** (`words`, the messages' version 10): how many files, words and texts were compared, and each place where six words of ours on end, or more, stand in a text of the game too: our file, the line, the word it begins at, how many on end, and in how many of the game's
  texts. A place is part of a text, all of one, or all of one that reads as a name; names stand last, for long names have to be alike. A hundred places at most, and the counts are of all. The row and the log's line
  (`beyond=`) say how many there were beyond those (K1030).
- **What is never told:** a word of either text, and which text of the game it was. The message has no field for them, so neither the page nor the log can have them. The launcher's case looks for the words in both.
- **Where it shows.** Tools › Devkit has a row more, "EldenNet's own texts", and a section "Same words" with the list. The log has a line `own_words` with the counts and one `same_words` for each place, so a pack of logs from an ordinary visit brings what is to be rewritten.
  A place found doesn't make the self-test fail: it says something about EldenNet, not about the player's game.

**Still open:** the first answer from the real game.

## 24. A sound file of the player's own, read by the reader (O277; proposal 0022 §4; 2026-12-26, `test/voice-files`)

A player may give a character, or their own, a voice from a file of theirs. The file, the page and the choice of the stretch are EldenNet's (proposal 0022). This is what the reader's program does with the file's bytes: one channel, 24,000 samples a second, 16 bits, in memory alone.

### 24.1 What is read

A file is told by what it holds, never by its name. At most 32 MiB, and of what is longer than ten minutes the first ten.

| Kind | What of it |
|---|---|
| WAV | 8, 16, 24 and 32 bits, floats of 32 and 64 bits, 1 to 8 channels (their mean), 8,000 to 192,000 samples a second, the extended form, MP3 inside a WAV. A length of nothing, of 0xFFFFFFFF or past the file's end means the rest of the file: programs that write as they go leave such |
| MP3 | by dr_mp3 0.7.4 (THIRD_PARTY.md). Names and pictures before and behind the sound are passed over. It counts as an MP3 only if it begins as one, and with three frames at least, for a chance find lies in many a file |
| XWM | the packets go to Windows' own decoder (`wmadmod.dll`), handed the head that the file has |
| FUZ | the lips are passed over, and what is behind them is read as above |
| OGG | where it holds Vorbis (`test/voice-ogg` d373568c8, K1123), by libogg 1.3.5 and libvorbis 1.3.7, which the game's own recordings need anyway. The first such stream of the file; its title and pictures are passed over unread. A page that is torn costs its own sound alone, and a file that was cut off is read as far as it goes. Code books of more than 16,384 entries, or of 4 million numbers together, are refused before they are made: an encoder's largest has 6,561 |
| else | Opus and FLAC, in an Ogg or not, M4A, WMA and everything besides: "unsupported" |

- **From one rate to another** goes a windowed sinc (`one_rate`). What isn't the tone lies 64 to 83 dB under it (8-bit files apart, which are no better themselves), and what 24,000 samples can't hold is gone instead of standing somewhere it doesn't belong.
- Quiet at the ends, loudness and the best stretch are Engine's side, on what comes back.

### 24.2 How it is asked (the messages' version 12, since the kind "ogg")

- **`file`**: the whole length, where this piece begins, and up to 128 KiB. A piece from 0 puts the file before it away; a piece out of its turn puts away the one on its way, and the answer is a fault.
- **Its answer** says whether the file is whole now, and then the kind, its own rate and channels, how it read, how many samples came of it and whether it was longer.
- **`file_sound`**: up to 20 s from a given sample on, answered as a recording's sound is. The program keeps the sound of the last whole file, until the next one begins or it ends.
- **`no_game`**, as the first message instead of `open`: a talk about the player's own files alone. No game is looked for; the files are answered and the self-test, and of everything else the answer is that it isn't there.
- **In `eldennet.dll`** (`PlayerFiles`, asked through `Recordings::file`) the files have a process of their own, which begins that way. So a file waits neither for a game that can't be opened nor for a long question about its recordings, and one that brings the reader down takes only itself with it. One piece goes at a time, one file after the other, at most four wait, and the process ends five seconds after the last.
- **What it tells:** once for each file, all of its sound together with what was read, or a word when the program isn't there or stopped. The log has one line a file: its kind, how it went, how long it took and how long its sound lasts.

### 24.3 How it stays harmless

- It is a stranger's file, so it is read where the game's recordings are: in the program of its own that has given up the right to write, with a limit on its memory (§13.2). `eldennet.dll` and the dashboard can't link the decoders: the configuration stops otherwise.
- No name of a file is in a message or in the log, and the reader itself logs nothing.
- **The message itself is held to it** (`messages.cpp`): of a sound that was read, a rate under 8,000 or no channel or more than 8 is refused, and so is more than ten minutes of sound. Whoever asks can trust the numbers without looking at them again.
- A fuzz target over all of it (`dk_voice_file`), and every cut and many a changed byte in the tests.

### 24.4 XWM: what is known and what isn't

- **FACT here, under Wine with GStreamer's decoder behind the same interface:** sound that we packed ourselves goes the whole way, as XWM and as FUZ, and comes out as the tone it was made of.
- **An XWM leaves out ten bytes that the decoder has to be told.** Those of Microsoft's own encoder are, LIKELY, always the same, with 0x1F as the options, and the reader puts them in. Our own packer uses other options, so this couldn't be proved here. **A real XWM of 212.7 s was read on the owner's PC with `prealpha.16` in 0.8 s, and sounded as it should** (K1131, FACT). No real FUZ has been read yet.
- **A Windows without the decoder** (LIKELY the N editions without their media pack): "unsupported", and the page can say so. The program loads COM only for such a file.

### 24.5 What EldenNet keeps of it (`test/own-voices-read` 52a554056; the DLL's side is Engine's)

The reader forgets a file when its process ends. What is kept stands in EldenNet's own folder on that PC, `voices\custom`: a folder for each person, the files by number, and `files.json` beside them. The player may have no other copy of what they gave us, so:

- **Only the player's own removal takes a file from the disk.** One that is there and can't be read stays on the list and says so; one that isn't there goes off the list.
- **A list that can't be read is never written over.** One that is held is asked for again. One that is broken, or a later EldenNet's, is moved aside to `files.old.json` first. A number that lies in a person's folder, listed or not, is given to no other file.
- **A new file is never put over another.** The player copies files into the same folder, also while EldenNet works on one. What already stands at a new file's name is theirs and gets a free name first, `4 (2).wav` for `4.wav` (`test/put-in-read`, in `prealpha.16`).
- **What couldn't be written is tried again** while the game runs, with longer pauses each time.

## 25. What a person's list holds (O285; proposal 0024; 2026-12-27, `test/persons-list`, messages version 15)

The owner allowed it on 2026-12-27: EldenNet reads from the player's own game what somebody's list can offer, and nothing beside reading. A row is told only when all that is asked on its way is known and holds now (0024). The question is `Choices`, the answer `ChoicesFound`; the reader's own process answers, and the game's words live in memory alone.

### 25.1 What is asked, and what comes back

- **Asked** as for the next lines (§20.11): a talk by its number, or a body by its map; the flags as they stand; and what is known that is no flag. Asked twice: the first answer says in `needs` which flags count, the second has them.
- **Lists,** 16 at most, of two kinds: the list one gets on talking to somebody, and the box with a question inside a talk, whose answers are always 1 and 2. Each says whether it may come up `first`, before anything was chosen, or else behind which answers of which lists (`under`).
- **Its `mark`** (version 17, asked for by Engine Support in ESQ71): the same number for a list at every reading of the same script, so that it is found again when others have come or gone with the flags. It is made of the machine's number, which of its states puts the list up, and the numbers that the script itself hands that machine. A number that hangs on a flag or an answer isn't in it. Two entries with one mark are the same list behind different answers. It goes through the pipe alone, into no log and no file.
- **Rows,** 80 at most on all of them: the answer's number, its text's number, whether it is `sure`, and what it `leads` to first: somebody's lines, a further list, the same as leaving without a choice, something else that the game is asked for, or nothing.
- **Not sure:** the row hangs on a flag of `needs`, or on something that is no flag, which `asks` names by its question's number. EldenNet tells nobody of such a row, unless the screen proves it (§25.5).
- **What a row opens:** the calls behind it with a first and a last number, LIKELY the rows of a shop's goods, with the call's own number (22 is LIKELY for buying, 46 for selling).
- **Words** of every row and every box that has a text (since version 18; before, only where something was sure: §25.5), from the menus' tables 33, 366 and 466, the first that has a text for the number. If those texts can't be read, the whole question fails: rows without words would look as if they had none.

### 25.2 How the script is gone through

- **Every way that may be taken, and not one way** as for the next lines. `talk_choices.cpp` goes through each state once for each case that matters: the machine it called still out or back with each number, nothing chosen or each answer.
- **Three kinds of question.** A flag that is told is so or not, and what needs it otherwise isn't there at all. What the player settles by standing there, a key or a moment's wait may be either, so nothing hangs on it. All else stands on the way as a condition, and two opposite answers cancel out where their ways meet again. So a line that only some players hear before the list doesn't make the list unsure.
- **Machines with no part in it** are gone through once, for what they come back with. A person with 60 rows and ten states behind each takes 5 ms here; a script made to take long some tenths of a second, and then `more` says that something may be missing.
- **Leaving** is told by what it does, never by its words: with that answer the script goes the same way as with none.

### 25.3 What it can't tell

- A row that hangs on what was chosen before on the very same list, and on no flag.
- In 8 of 100,000 scripts made up by chance a row is still called sure though it hangs on what isn't known. I followed two of them. In one, two ways meet and a list is up on one of them alone: it counts as up on both. In the other, one thing is asked three times on the way with changing answers: the one in the middle is forgotten.
- In 2 of the same 100,000 a row is told only once the flags are known. Why isn't looked into: it is a row too few, for as long as something is unknown.
- Whether the list comes up now. "Sure" is about the row and not about the moment: a person who is hostile, or whose talk waits for something else first, has the same sure rows.
- What the script itself sets on its way: it counts once the flag stands, so the question is asked again when one of `needs` changes.
- How many goods a shop has, their prices or their order: the reader opens no data table (§12.1).
- Which rows of a real list are sure is only known once the real scripts are read in play. The counts for the log (lists, rows, sure ones, `asks`, `needs`, milliseconds) hold no text and no text's number.

### 25.4 How it was tested

- Invented scripts for each rule, the program as a whole on an invented game with such a person, and the message's own rules on every answer.
- **Against the other way of running a talk:** 8,000 scripts made up by chance stand in the tests. Wherever `next_lines` comes to a choice, its answers have to be among the sure rows; behind each answer, those of the next choice too; and an answer that lines follow may not be told to lead to nothing. That found five faults that no example of mine had shown. Of 100,000 further ones 11 still differ, each time by a row that is missing, not told as sure, or told to lead to nothing.
- **Against itself,** for a row too many, which that comparison can't show: 2,000 of these scripts with three flags unknown, and then with each of the eight ways these may turn out. What was sure has to stay sure, and nothing may come up that wasn't told of. That found three more faults, all of them rows called sure that weren't, or left out where a way back alone leads there (y1.216).
- Faults put in on purpose (y1.215, y1.216), the sanitizers, and a fuzz target (`dk_choices`).

### 25.5 An open entry, and the number of lines on the screen (2027-01-01, `test/every-line`, messages version 18)

0024's rule is that a row is told only when all that is asked on its way is known and holds now, so that neither the prompt nor our screen tells of a row that the game doesn't show. The game's own window tells the same of a row that the script leaves open:

- **As many lines as the list has entries:** each of them stands there, the open one too. It is then as sure as the rest.
- **Only as many as are sure:** the open one isn't there.
- **Anything between:** with two open entries or more nobody can tell which one it is. Nothing is told.
- **Never** where the reader left something out (`more`), where the window's kind wasn't read, or where another list or a yes or no could stand there. Then the open entry is counted, and has no words.

For that the reader's process gives the words of such a row as well, and those of a question whose way there is open. They are held in the DLL's memory. `open_question.cpp` passes them on to the chat box and the model only in the first of these cases. They stand in no log and no file, as before, and the offers made without a window (`own_list`'s sure entries) still know the sure ones alone.

## 26. Which movements a body has, and where a script has it play one (DataPiler's DP66; 2026-12-28, `test/turning-steps`, interface 27)

The owner allowed it on 2026-12-28: "Allow turning steps". EldenNet turns somebody who is spoken to towards the player, and in the owner's test a person's feet slid. The game has movements for turning on the spot. This section tells how the reader finds out which bodies have them, and whether the game's own scripts use them.

### 26.1 What is asked, and what comes back

- **`en_dk_movements`** takes a character's number (the one in its model's name) and up to 64 movements by their numbers: the set times a million, and the number in the set. For each it tells whether the body has a file of its own for it, what the body's tables say of it (nothing; it stands for itself; it moves as another does; it is another; not clear), and how long it lasts, by its own file or by the other's.
- **`en_dk_plays`** takes a map, bodies and movements by their numbers, and tells each step of the map's event script that has one of these bodies play a movement or turn to somebody: event, kind of step, movement and target.
- **What is not told:** which other movements a body has, and anything of how one looks. Of all else in the files there are counts.

### 26.2 What is read: leads, and what bears them out

Where the files lie and how they are laid out I know from memory and from what is commonly known of such games, not from another tool's code. Each lead has a count beside it that says whether it holds:

| Lead | Borne out when |
|---|---|
| A body's movements lie in one binder of its own, in up to a hundred parts, or in parts by their sets | `binders`, `split`, `by_set`: most of the bodies asked about have at least one |
| A movement's file is named by set and number, and its number in the binder is a thousand millions more than these | `agree` is near `files` (0 where the binders give no numbers) |
| A table has an entry for each movement that can be played, in rising order, and says whether it takes another's | `tables_amiss` is 0, and `entries` is no less than the files |
| How long one lasts stands in seven numbers that check one another: the pictures, the blocks, the most pictures in a block, how long a block lasts, one over that, and how long a picture stands | `silent` is far below `looked` |
| Step 18 of the scripts' bank 2003 has a body play a movement; step 14 of bank 2004 turns one body to another and may name a movement | The movements in these steps are ones that bodies have; and a step of any other kind that holds a body and a movement asked about is told too |

- **Nothing is unpacked further.** How long a movement lasts is found by those seven numbers alone, wherever they stand in its file. Two different answers in one file are none.
- **A movement in two places:** the binder that every body has is read first, then the parts. The first that says how long it lasts is kept.
- **Not seen:** what the game's own program or a talk script has somebody play. The talk scripts' turns were asked for by DP60.

### 26.3 How it was tested

- Invented binders, tables and scripts for each rule; the library as a whole on an invented game; DataPiler's two steps with the real library on another.
- 24 faults put in on purpose. Three went by unseen at first: which of two faults is told, a block's length held against its pictures, and the body 0. Each has its case now.
- The address and undefined-behaviour sanitizers, and a fuzz target each (`dk_movements`; `dk_script` now looks for played movements too), 90 seconds without a fault.
- On the game's own files (2026-12-28, `en-0129`, game 2.7.2.0): every lead of 26.2 held. 27 of 27 bodies read in 0.6 s, from 54 binders, 16 of them a part and 11 by sets; `agree` is `files` (9,797); no table amiss of 662, with 17,527 entries; `silent` is 0 of 79. Of the scripts, 586 were read, and no step of another kind holds one of our people and a movement asked about. What it says of people is y1.227 and y1.228.

## 27. Which movements turn a body on the spot, whatever their numbers (DataPiler's DP67; 2026-12-28, `test/turning-steps`, interface 28)

The owner allowed it on 2026-12-28: "Allow wider look". Section 26 looks for numbers that are named beforehand, and the body of an ordinary human has none of the four by which others turn. This section finds a body's turning movements by what they do.

### 27.1 What is asked, and what comes back

- **`en_dk_turnings`** takes a character's number and up to 64 movements by their numbers, or none. It tells, for each of these whatever it does, and for every other movement of the body that turns it on the spot: how far it turns the body and to which side, how far from its beginning it ends, and how long it lasts.
- **On the spot** means a turn of 20 degrees or more that ends less than a metre away. Of all others there are counts alone; the turning ones are also counted by their side and by how far they turn, in four steps.
- **What is not told:** how the limbs move, the way between the beginning and the end, and which other movements there are.

### 27.2 What is read: leads, and what bears them out

These too are known from memory and from what is public about the format. No tool's code was read for them.

| Lead | Borne out when |
|---|---|
| A movement's file is a box of boxes, each with its size and four letters; two are read, the data and the list of what stands where in it | `other` is next to 0 |
| In the data stands the way of the whole body: two axes (upright and ahead), how many seconds it lasts, and the number of an item with its moments | `read` is more than next to nothing, `unclear` next to 0; the bodies that are known to have steps for a turn have one here |
| It lasts as long as the curves of the limbs, whose length section 26 reads on its own | `agree` is near `read` |
| A moment is four numbers: where the body stands, and how far it is turned | The four numbers by which 2010 and 3200 turn come out as turns that differ in side or size |

- **A way is known by its look,** not by a table of the file's kinds: those may stand in a file of their own. Two ways in one file that differ are none.
- **A turn past the back** is followed from moment to moment, never more than half round at a time. So 90 degrees across the back are 90, not 270.
- **Which side is which** the numbers don't say. The known bodies' turns or a look in play does.
- **Only a movement's own file is read.** One that takes another's is told by section 26.
- **Not seen:** a turn that the game makes by its own program while a movement without a way plays.

### 27.3 How it was tested

- Invented files for each rule, and for each way in which one can be spoilt; every shorter piece of a good file; the library as a whole on an invented game.
- 33 faults put in on purpose. Three went by unseen at first: the height left out of the distance, a file that is packed for itself, and which of two faults is told. Each has its case now.
- The address and undefined-behaviour sanitizers, and the fuzz target of section 26 (`dk_movements`), which now reads its input as a way as well.
- On the game's own files: `en-0130`, below.

### 27.4 What the game's files said (en-0130, 2026-12-28, game 2.7.2.0)

- **The leads hold,** as far as they were seen: 93 movements of 12 bodies came out as clear ways, all 64 that section 26 also reads last as long by both readings, and the steps for a turn that were known beforehand (2010, 3200) come out as 90 and 180 degrees.
- **Not seen:** `other`, `unclear`, `read` and `agree` of each body. These lines of the log were left out for a word in them that is also a name in the game (y1.226). DataPiler's next version words them anew.
- **What came out** is y1.229: the human body has steps for a quarter and a half turn to each side.
