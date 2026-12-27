# The devkit

EldenNet's own read-only reader of the player's Elden Ring files, for EldenNet in the game, its launcher, DataPiler and,
later, plugin authors. The decisions are O73 to O75, O79 and O102; the plan is
[proposal 0002](../docs/proposals/0002-devkit-and-off-game.md), and the reader's design is proposal 0013.

## What is built

| Part | Where | What it does |
|---|---|---|
| `en_devkit` | `include/en/dk`, `src` | The reader: finds the archives' keys, looks a path up in them, decrypts a file, unpacks it with the player's own Oodle library and opens a binder. `install.hpp` is the way in. Then the map's files and the text, each a pure reader of bytes: `model`, `placement`, `texture`, `tile_mask`, `text`, and `paths` for where they lie; `material` and `picture_packs`, which find the pictures that a model's pieces wear (0013 §19.8); `pixels`, which makes plain pixels of the two packed formats the map's pictures and the icons have, BC1 and BC7, whole or one tile at a time; `map_tiles`, which gives one of the map's pictures by its numbers; `icons`, which gives an icon's pack of textures by its number; `map_area`, which leaves of a picture what is map; `land` and `heights`, which work out how high the ground of an open world lies, for the map in relief; and `caves`, which finds the floor of a map under the ground (0013 §14) |
| `en_devkit_trial` | `include/en/dk/trial.hpp`, `src/trial.cpp` | The key trial. Only the command links it |
| `en_devkit_cmd` | `cmd` | `eldennet-engine devkit keys`, the key check; `devkit check`, which compares what the reader gives with files that another tool unpacked; `devkit map` and `devkit text`, which read some of the map's files and the English text tables and answer in counts and measures; `devkit map` also says which event scripts hold a given number, and `devkit text` how many of the lines that Lodestar's reports tell of have a text. `devkit words` holds text of our own (`--ours`, files or folders) against those tables and says where six words on end or more of ours stand in a text of the game as well (`en/dk/own_words.hpp`; MEM §5.6's `kb-draft --check`): our file, the line, the word it begins at and how many, never a word nor which text of the game it was. Their reports are of the kinds `devkit_keys`, `devkit_check`, `devkit_map`, `devkit_text` and `devkit_words`. What a command says also goes into a log beside its report (`say.hpp`). The executable is given by its path, chosen in a window (`--ask`) or found (`--installed`, `installed.hpp`) |
| `en_devkit_library` | `library` | `eldennet-devkit.dll`, the reader behind a plain C interface, for DataPiler's own helper process on the player's PC (DataPiler DP39). It opens an install and hands over texts, each with its table and number, the characters a map places, each with its numbers and its place, the places on the map's sheets with their masks, and one tile's pixels at a time, the map alone unless the whole tile is asked for, the heights of a sheet's ground or of a cave's floor, the great fights' numbers out of a map's event script, where such a script sets a flag that the caller names, which flags it asks before it sets such a flag, and before it switches a character that the caller names on or off, where a map's talk scripts set or clear a named flag and what they ask before, every flag of up to ten talks that the caller names, how many of the icons, or of the characters' images, have which format, size and number of levels, and counts over the talk scripts, the voices' recordings, the characters' models and those models' colours; it has no call that gives a file, takes a path within the archives or lists one. `eldennet_devkit.h` is the interface. The default build leaves it out, and no other package may hold it |

| `en_dk_messages` | `messages` | What EldenNet's dashboard and the program below say to each other, written, read and checked by one text of the rules for both sides (0013 §13.3, §13.4). It holds nothing of the reader, and it is all of the devkit that `eldennet.dll` may link: the configuration stops otherwise |
| `en_devkit_voices`, `en_devkit_sound` | `include/en/dk`, `src`, `vorbis` | People's voices: which recordings make a sample of a voice, and the sample decoded, below. Only the second has libvorbis behind it (`cmake/vorbis.cmake`; THIRD_PARTY.md), and neither can reach `eldennet.dll` or the dashboard |
| `en_devkit_voice_files` | `include/en/dk`, `src`, `mp3` | The player's own sound files for a voice, below, with dr_mp3 behind it (`cmake/mp3.cmake`; THIRD_PARTY.md); it can't reach `eldennet.dll` or the dashboard either |
| `eldennet-devkit-child` | `child` | `eldennet-devkit.exe`, the reader in a process of its own, for the dashboard's tools while the game is closed (0013 §13; proposal 0014) and for the game's next lines (proposal 0018) and voices (O260). It answers through its two pipes: a self-test, which maps there are, one tile of a map, a binder's text tables, one text, how many icons there are, what one icon's pack holds, one tile of an image in it (0013 §18), the next lines of somebody's talk (0013 §20), a sample of a person's voice (0013 §21), the sound of a file that the player hands in (proposal 0022), and where EldenNet's own shipped texts, which are built into it, have words of the game's (0013 §23). It has no command line, writes no file and no log, gives up the right to write before it reads its first message, and ends when its input closes. Its first message names the game, or says that there is none: then it takes the player's sound files alone. `eldennet.dll` starts it for the pages under Tools, with the game closed and only once the player has agreed to Safe use there; a talk's next lines and a voice's sample are asked for while the game runs, each behind a setting of its own (O267, O260) (`src/eldennet`: `devkit.hpp`, `win/reader_process.hpp`) |

The key check and the match passed on the owner's PC on 2026-12-22, on game 2.7.2.0: the keys, the indexes, the paths,
the encryption, the digests, the packing and the binders are facts for that version (0013 §9). So are the map's models,
placement files, pictures and masks, the binder in two files and the text tables, since `devkit map` and `devkit text`
ran there the same day and gave the map research's own measures, the expansion's too (0013 §12.3).

The game also holds map files of older versions, 218 of its 1,315. The placement reader takes one only when the file
itself bears the form out: it reads to its end, every model and part has the next number of its type, and every
character stands with a character's model.

An event script is read for four things and for nothing else: its great fights, that is whose name stands on a health bar
and which flags are set as the foe falls (DataPiler DP43, 0013 §15); where it sets a flag that the caller names, or takes
it back (DP44, 0013 §15.6); which flags an event asks before it switches a body on or off that belongs to a character
the caller names (DP50, 0013 §15.11); and which it asks before it sets a named flag or takes it back (DP53, 0013 §17).
For the last two the reader follows each event as a flow (`event_flow`, `ways`) and tells the ways that lead to a step
apart, each with the flags it needs set and those it needs clear.

A talk script is read for two things and for nothing else: where it sets or clears a flag that the caller names, with what
it asks on the way there (DP52, 0013 §16), and which flags it sets, clears and asks at all, for up to ten talks that the
caller names (DP54, 0013 §17). Nothing of what is said is handed over, nor the number of a line.

For O267 a talk script is also followed, by what is known now, to the lines that it would say next (`next_lines`, 0013 §20):
up to the next choice or the end, with the lines behind each answer, or to what it asks that isn't known. `talk_leads` holds
which calls and questions of the game's scripts are which, and `talk_scripts` finds a body's talk and the talk's script.
The dashboard asks for them with the game's flags as they stand (`Lines` in `messages.hpp`) and gets a line as its row of
the talk sheet, never what it says; they stand in no file and no log. The first count below uses the same code: it stopped
at the first wait of every script, which is mended, and the next one tells how far this gets (0013 §20.9).

A person's voice is taken out of the player's own files for one use, a sample for the player's own voice server (0013 §21,
O260, O270). `voice_banks` finds the recordings that a voice number leads to, and where each lies, without keeping a bank
open; `voice_names` finds the beginning of the sound's name for longer numbers, which the expansion has. `voice_people`
tells from the player's own texts and banks who has a voice, which recordings are whose, and by the talks' scripts whose a
line is where two people's voices begin alike. `voice_sound` decodes one recording, in memory alone: 16 bits, one channel,
at most 60 seconds, written to no file and no log. The sound engine leaves the code books and some bits out of its
recordings, so the decoder first writes the plain Vorbis stream's heads and packets (`vorbis_set_up`), and libvorbis does
the rest. The tests make their recordings with libvorbis's own encoder and compare every sample. Of the game's own, 45 of
EldenNet's people had a sample in the first log from a player's PC (WHY§1989). The program `eldennet-devkit.exe` answers with them in three questions: who there is, what one of them says,
and the sound of one recording. Which recording is used is for whoever asks.

A player may give a character, or their own, a voice from a sound file of theirs (proposal 0022). `voice_file` reads it
in the same program and in memory alone: WAV of every usual form, MP3, XWM, FUZ, and OGG where it holds Vorbis, told by
what the file holds, never by its name, at most 32 MiB and of it the first ten minutes. It makes one channel of 24,000
samples a second out of it, which is what the speech servers take (`one_rate`). An XWM's sound is unpacked by Windows'
own decoder (`child/wma.cpp`): where Windows came without it, the answer says so. It comes in pieces and goes back in
pieces, and the program keeps the sound of the last file until the next one or its end.

The dashboard's viewers (Tools, in Developer mode, with the game closed) show pictures of three kinds. All are made in
memory, go to the page that asked for them and stand in no file.

- **The map** (`map_tiles`, `map_area`; 0013 §13): the game's own tiles of a map sheet, cut to the map.
- **An icon by its number** (`icons`, `texture`, `pixels`; 0013 §18): the pack in high quality, or the one in low where
  there is no other. `image_forms` had counted before which formats the packs hold (DataPiler DP55).
- **A character's model** (`model`, `model_view`; 0013 §19): drawn by our own code, on the processor, from 24 sides and 13
  heights, whole or a piece alone. `model_colours` finds what each piece wears: `material` reads which picture a material
  names, `picture_packs` in which pack it lies. A piece whose colours aren't found is grey.

EldenNet's own texts can be held against the game's (`own_words`; 0013 §23): six words on end that a text of the game has
too are told by their place in our file and by how many of the game's texts have them, never by which text or by its words.

These counts tell what later work needs to know before it can begin (`en_devkit_counts`). None hands over the number of a
line, a text, a script, a recording or a character.

- `talk_count` (0013 §20.9, DataPiler DP58): which kinds of steps and questions the talk scripts are made of, how long the
  runs of a talk's rows are, whether a person's rows are their own, and how far `next_lines` gets in each script and
  what it halts at.
- `voice_count` (0013 §21.4, DP59): the voices' banks (`sound_bank`) and recordings (`recording`), by packing, rate and
  length, how many rows lead to one, and whether a person has enough of them. And of the sounds that nobody hears (DP65),
  made as silence or packed with nothing in them: how long they are, in how many banks, and whether a row leads there. A
  recording is read by its head and by where its packets begin and end. **Nothing is decoded there and there is no sound:** the library that counts can't reach the
  decoder. What we know of the packing comes from the
  descriptions in ww2ogg (Adam Gashlin, BSD-3) and vgmstream (ISC); the code is our own.
- `model_count` (0013 §19.4, DP57): of up to 200 characters, spread evenly, how large the models are and what hangs on a
  joint.
- `colour_count` (0013 §19.8, DP64): of the same characters, how many pieces of the models get to a picture with their
  colours, by the material that each names and the packs of pictures that its path leads to; where the others stop; and in
  which formats and sizes those pictures are. It has borne out what `material`, `picture_packs` and the reader of models say
  of colours, for the game's version 2.7.2.0: 2,774 of 2,835 pieces get there.

What the steps of both kinds of script mean is known from other projects' notes alone, so each is a lead until a run on the
owner's PC bears it out (0013 §15.5, §15.7, §15.12, §16.7): the counts that come with the answers are for that.

A look-up opens only the few blocks of an index it needs, and reading waits for the disk, so neither belongs on a
thread of the game's. Whoever looks up thousands of paths asks for `keep_rows()` first: the blocks with the files' rows then
stay open in memory until the install is closed, which DataPiler's library does and nothing else. The devkit starts no thread.
Several threads may read one `Install` at a time, each with an `Unpacker` of its own; behind the library's C interface that
is `en_dk_open_again`.

## The rules it keeps

- It reads files, never the game's memory: the link rules in `CMakeLists.txt` stop a build that would let it.
- A key is taken from the player's own game when used. It is never stored, printed or logged, nor is where it lies.
- Nothing of the game is in here: no file, text, key, path list or byte of its code. The tests invent all they read.
- Commands print, log and report counts, numbers and checks only. A text goes from the reader to its caller and nowhere
  else: `cli_test.py` looks for one in everything that `devkit text` and `devkit words` say.
- `eldennet-devkit.exe` hands a text, a tile, the names in an icon's pack or the rows of a talk's next lines to the
  dashboard, which asked for it, and to nothing else. The build stops when it imports anything but the system's plain
  libraries, so it has no way to the network.
- Every reader treats its input as hostile, and has a fuzz target (`fuzz/dk_*`). So do the messages, both ways.
- `--installed` finds the game as EldenNet's launcher does, with the launcher's own code: the one `launcher.toml`
  remembers, else the one in Steam's libraries. It only reads them, writes nothing there, opens no window and says which
  of the two it was, never where. With no game to find, the command says so in one line and ends with 8. Only
  `en_devkit_cmd` links the launcher's code: the reader and DataPiler's library do not.

## Tests

`ctest -R devkit` runs `en_devkit_tests`; in the Linux builds also `en_devkit_power` (the RSA operation against Python's
arithmetic), `en_devkit_pixels` (the packed pixels against Pillow's; skipped where Python has no Pillow, which nothing
else needs), `en_devkit_cli` (the commands on an invented game folder that Python writes) and `en_devkit_library` (the C
interface on such a folder, from C++ and from Python, in a library built for the tests under a name of its own) and
`en_devkit_child` (`eldennet-devkit.exe` through its pipes, by a second hand's messages: every question, every rule broken,
and that it is gone at once when its input closes or whoever started it is killed). `child_test.py` and `library_test.py`
take `--wine` for the Windows builds.
`tests/invented_voice.packed` is seven seconds of tones made by `spoken()` and `murmur()` of `tests/spoken_sound.cpp`: a
recording with a sound in it for the stand-in game of `tests/fakegame`, which has no encoder. Nobody's voice is in it.
`en_devkit_reading` is the second half of `en_devkit_tests`, so that the two run side by side. Under Wine, `cli_test.py` with `--wine`, `--game`
and `--oodle` also plays the part of `devkit check` that runs beside the game.

The package for the owner's PC is `python3 -I tools/spikepkg/build.py devkit`, from a clang-cl Release tree labelled
`0.1.0-devkit.N`. `build.py library`, from the same tree, makes DataPiler's, which
DataPiler's own release takes into its folder (DataPiler DP45).

## Safe use

The EldenNet devkit reads your own copy of the game on your own PC, so that you can make and check mods and study your
own install. It never changes the game's files, keeps no keys and shares nothing. The viewers are for looking at your own
copy.

What we condemn: sharing the game's files, models, textures, text, sounds or keys; using the game's content
commercially; leaking unreleased content; cheating, or any use online or against other players; getting round
anti-cheat; using a copy of the game you do not own; using the viewers to pass the game's assets on, as images, captures
or copies. The devkit is not built for any of these, and we will not help with them.
