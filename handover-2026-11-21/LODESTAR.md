# Lodestar's status, 23 November 2026 (fourteen read-only rounds run, the fourteenth spoilt by GraceUI's presence; its rerun built; the far fields built; the characters manager's places in the layout as leads; the save's slot not yet found)

**The newest status is [LODESTAR-2026-12-28.md](LODESTAR-2026-12-28.md); below, the rules for a sitting still hold.**

For the next sitting of the Lodestar session, or a new session that takes it over. Read [HANDOVER.md](HANDOVER.md)
first; this file adds only where Lodestar's own work stands.

## Where things stand

| What | Where | State |
|---|---|---|
| Proposal 0005 | `docs/proposals/0005-lodestar.md` | Accepted: O101 (b), O102 (a) and O103 (a), each as recommended |
| L1: the catalogue (`gal/ids.toml`, `ids.hpp`) and the build's table (`layout.hpp`, schema 2) | engine dc18c95 | Done, merged |
| The resolver: placement and witness checks, `Library` (`resolve.hpp`) | engine 440233e | Done on invented images, merged; nothing in the DLL reads through it yet |
| L2: shapes (`shape.hpp`), the accessor as a recipe (`gal/recipes.toml`, `recipes.hpp`), discovery by the shape, `gal/patterns.toml` withdrawn | engine 700d54e, 21c5b02 | Done, merged: `gal/` holds no byte of the game. The fake game's harness passes 105 of 105 with the shape in use |
| L3: the finder (`lodestar.hpp`, `eldennet-engine lodestar find`), report kind `lodestar` schema 2, the `find` package kind | engine 9edf1c0, 4569730 and the commit after | **Done.** The owner ran it twice on 2.7.2.0 (2026-11-22; `docs/ops/probes/2026-11-22-l3.md`): the shape stands at 7,077 places, all accepted, 217 statics to 217 class objects; the pattern's 4 further sites are rightly left out. `gal/recipes.toml` holds the count |
| L4: the reader on a thread of EldenNet's own (`ReaderLoop`, steady reading), a start through the build's table (`Library` in discovery), eldennet.dll's T2 | engine 4741f2a | **Done.** The DLL starts Discover, WaitEngine, Reader, FirstReading, Ready, calls nothing of the game and registers nothing; on the fake game under Wine it reads ten times a second, the hub's tasks stay the program's own and none of our slots is ever called. The watch block's `reader` and `first_reading` states and the `reader` thread kind were appended. `install_task` and the getter remain only for the probe's R1 round, until L5 |
| L5: the read-only round. `lodestar::name_instances`, `merge`, `draft_table` and `Trial` in en-gal; `probe_read.cpp` in the DLL's probe build; the launcher's `--read`; the `read` package kind and `README-READ.txt.in` | engine 1cc712a, e82d795, 0c2a25a, 0fca63e | **Built; the owner's run is to come.** On the fake game under Wine the round names all eleven managers by their instances' classes (none at a first pass made before the game has them, all at a later one), reads them about 340 times in 34 s with no fault, writes a lint-clean report and a draft table of 14 leads, and the fake hub sees no task of ours. `gal/ids.toml` records each manager's and class's older label (`was`), by which a lead finds its id |
| The owner's read-only run (2026-11-22; `docs/ops/probes/2026-11-22-l5.md`) | package 0.1.0-lodestar.3; the table in the engine's `gal/layouts/2.7.2.0-ww.toml` | **Done, reviewed.** Eight of the eleven managers named and placed (`task_hub`, `characters`, `session`, `hud`, `menus`, `loading`, `camera`, `param_store`), the two character classes and the groups' table: 11 entries in the build's table, all leads. The reader read for 19 minutes, 11,552 readings, with no fault of any kind. Not named: `event_flags`, `world_clock`, `messages` |
| The second read-only run and its logs (2026-11-22; the same record) | package 0.1.0-lodestar.5 | **Done, reviewed.** The same eight at the same places; 4,402 readings with no fault. Its logs showed that `messages` was found behind two slots of the data and the report lost it (`merge`), that `event_flags` is behind no slot, and that 97 in 100 of the searches' candidates were refused when asked. No clock found; one strong candidate for the play time |
| The search fixes and the accessor's other shapes | engine 66c8675 | **Built, not yet run by the owner.** What a search finds is kept through later passes; several slots with one object name the manager; candidates are asked for first and refusals counted by reason; the searches share 4 ms of a step; the rising search keeps the best; a member search and a count of a class's objects in the image's data; five variant recipes (`accessor_near`, `accessor_gap`, `accessor_gap_near`, `accessor_compare`, `accessor_compare_near`) on two new forms (`skip_one`, `compare_slot`), counted beside the accessor's own; report schema 3 |
| The third read-only run (2026-11-22; the same record, "The third round in game") | package 0.1.0-lodestar.6; engine 546b085 | **Done, reviewed.** `messages` named (two slots of the data, one object); 12 leads in the build's table; the eight others unchanged a third time; the refused values were no addresses; the reader kept 9.8 readings a second; the variants counted (1,279 places, the same managers again, 2 new statics; `accessor_gap_near` withdrawn). `event_flags` in none of the places looked; `world_clock` has only a class under a longer name |
| The fourth round's build | engine 606167d | **Built, not yet run by the owner** (the owner agreed to the wide scan on 2026-11-22: "Yes, scan it"). Naming by a class under a longer name (`by_related`); the flags' store as a lead on trial (`flag_store`, no id); the member search over 0x4000 bytes; what the two new statics hold; the code's references to a slot as a search-named manager's witnesses; and the object scan (`probe.hpp`'s `ObjectScan`): the game's private, writable memory gone through once for an unnamed lead's table of methods, then up to three times for what holds what was found. Report schema 4 |
| The fourth read-only run (2026-11-22; the same record, "The fourth round in game") | package 0.1.0-lodestar.7; engine f857bfb | **Done, reviewed.** The event flags' store is behind one of the accessor's 217 statics (held from the title on), and no object of the flags' manager's class exists in the 7.7 GiB the scan read; the world's clock is a part of another manager's object (1,024 bytes in, a pointer to it 192 bytes in), with no static of its own; `messages` has its witnesses (the slot 238 instructions refer to). The scan was far slower than estimated (19.75 GiB in 13 minutes, unfinished) and slowed the reader to 7.5 readings a second |
| The fifth read-only run (2026-11-22; the same record, "The fifth round in game") | package 0.1.0-lodestar.8; engine d613651 | **Done, reviewed.** `event_flags` named (the store; 183 sites): ten of eleven managers, 13 leads. 15,878 readings with no fault. The play time's field found. The object of the clock's class does not hold the time. The report passed its size limit after half an hour; the careful reads proved slow (half a millisecond each) |
| R1's clean-up (O106) | engine 3e11238 | **Done, merged.** The first in-game round's code, launcher step, package and cases removed |
| The sixth read-only run (2026-11-22; the same record, "The sixth round in game") | package 0.1.0-lodestar.9; engine 8e7295d | **Done, reviewed.** `save_data` in the table by the invariant recipe: 14 leads. The reader at 9.6 readings a second. No slow clock in any static's object; a fast one not ruled out there. The report lost every watched word (the fallback was too blunt) |
| The seventh read-only run (2026-11-22; the same record, "The seventh round in game") | package 0.1.0-lodestar.10; engine b0a2fa7 | **Done, reviewed.** The time of day found (hour and minute packed into one word behind static 64422792; told by the owner's two passings of time). The flags' blocks and tree have candidates. The reader at 9.97 readings a second. The sweep's list missed what the owner did; the play time's invariant was refused by its margin rule |
| The eighth read-only run, with the tester's panel (2026-11-22/23; the same record, "The eighth round in game"; roadmap S10.1.l) | package 0.1.0-lodestar.11; engine 3030114, the table at a6cdf26 | **Done, reviewed.** The panel worked on the owner's PC. `world_clock` in the table by the invariant recipe: 15 leads. Bits set in the flags' stretch around both confirmations. The reader at 9.98 readings a second |
| The ninth read-only run (2026-11-23; the same record, "The ninth round in game") | package 0.1.0-lodestar.12; engine 620dcd7 | **Done, reviewed.** The tree beside the flags read whole (11,930 records): key, mode and block index placed; a block is 125 bytes at the holder plus index times 125; the flips at the owner's marks decode to round flag numbers. The lead's "offset" is an index. The panel's button change ran |
| The tenth read-only run, and the reader's correction (2026-11-23; the same record, "The tenth round in game") | package 0.1.0-lodestar.13; engine 6d56207, the flags' fields at e864140 | **Done, reviewed.** The reader's way down the tree arrived at the record of every joined flip; the store keeps the divisor 28 bytes in; the flags' fields are in the layout as leads. L6's three subjects are placed |
| The eleventh read-only run: EldenNet's own reader on the flags (2026-11-23; the same record, "The eleventh round in game") | package 0.1.0-lodestar.14; engine 998d078 | **Done, reviewed.** `discover` through the build's layout works on the game (a partial pass, 19 ms, 12 items from the table, none refused); `ErBackend::flags_alone` read the flag set in every playthrough as set, 44 frames, no fault. The marked flags were not compared: the tree's walk was 47 records short when the owner quit |
| The twelfth round's build: the game's state by what it holds at the title and in the world (roadmap S10.1.m) | package 0.1.0-lodestar.16; engine 082127f | **Done, reviewed** (the record's "The twelfth round in game"). The backend read the four flags the owner changed, and the always-set one, as set: five of five agree. The state search ran clean (four looks, none overrun) and hit 15 slots, so it named none; by the owner's word (the character is third in the list of saves, so slot 2) one hit alone fits: static 64543992, the 32-bit field 1,136 bytes in (LIKELY). Its candidates were only the 1,397 slots live at the title |
| The thirteenth read-only run: the game's state by two characters, and the character search (roadmap S10.1.m; the record's "The thirteenth round in game") | package 0.1.0-lodestar.17; engine 63122b6 | **Done, reviewed.** In the characters manager (absent at the title; its object over 127 KiB): the main player's word at 0x1E508, the near list at 0x1F1E8 (16-byte elements, the address first, a fraction at 8), two lists of addresses at 0x1F1C8 and 0x1F218, the player set at 0x10EF8. In the player's object: the holder of parts at 0x190, the character's sheet at 0x580 (the class the save data points at 8 and 16 bytes in). All LIKELY, none in `gal/`: the manager's places lie past the layout's 0x4000 cap (Engine's to rule). The game's state: the candidate read 4 and 2 for the list's first and third character; the owner's save file shows those are slots 0 and 2, so the candidate is not the slot; the round named nothing |
| The fourteenth round's build: the save's slot by two numbers, the parts watch (roadmap S10.1.m) | package 0.1.0-lodestar.18; engine 6d10b11 | **Built, not yet run by the owner.** `PairSearch` (the field that reads 6 then 2), the character search's one look in the second world, `PartsWatch` (position by walking, health by a hit and a heal); fourteen tasks, eight marks |
| The layout's bit-run type, and the clock's and the play time's fields | engine a5efb98 | **Done.** `bits{word, shift, width}` in en-gal's layout (ARCH §6.3's dated note); `world_clock.hour`, `world_clock.minute` and `save_data.play_time` in the build's layout as leads |
| Digests | — | Moved to L7 (WHY§311): v1 calls no function of the game |
| The text for ARCH and DESIGN (proposal §15) | `docs/lodestar` | Written as dated notes and changed rows: ARCH §1.2, §3.2, §6.2, §6.3, §6.4, §6.10; DESIGN §2.1, §4.2, §16.1 |
| The design document, with a code for `wp` | `docs/lodestar` | Not started |

Engine holds the numbers: O101 to O103; Lodestar's drafts are placed up to WHY§332 (next free: 333, before the
three sent with the second round); S10.1.k carries the steps. Only `design/v1-proposal` and `feat/engine` go into `main`; Lodestar's branches reach it through them.

## The package and the sweep

Install the sweep from Skyrizz's working branch, `feat/skyrizz-lite`, not from its default branch: check that branch
out in the Skyrizz checkout, then `python3 -I tools/privsweep/privsweep.py install`. The sweep's code is the same on
both, but only the working branch's `allow.txt` has the reviewed lines the packages need, among them the one for
authors' addresses inside a file named `THIRD-PARTY-NOTICES.txt` (Skyrizz c68a948).

Lodestar's first install came from the default branch, so its sweep was stricter than the others' and refused
`EldenNet-Find.zip` for toml++'s author's address in its licence notice. Before Engine's answer arrived, the owner
chose "Allow that one address" in Lodestar's chat, and Lodestar committed a line for it on this session's own branch
in Skyrizz, `claude/serene-tesla-aan6oc` (cece89f). **That commit is redundant and should not be merged**: the
working branch already covers the case. The package (SHA-256
75989ada93cae98b70515d374d3cba19ff3e42c1af6a3f4952d488e442b5bdb5, built from engine 9edf1c0) passes the working
branch's sweep as it is, and **was sent to the owner on 2026-11-21**. Everything pushed and sent before had passed the
stricter install. To rebuild the package: BUILD.md, "The spike package", the `find` kind.

One more line since (2026-12-18, the owner's "Allow that line"): the email rule, EldenNet's own setting key
`journey.pictures` after one character, only in `eldennet.dll`'s strings view (the thirty-fourth round's record
says why). It is on `claude/serene-tesla-aan6oc` at 4ffe7e80, which is the working branch merged in with its
`allow.txt` taken whole and this one line added; Lodestar's sweep is installed from that checkout. The working
branch does not have the line until whoever keeps it takes it.

## What comes next, in order

1. **The fifteenth round is reviewed (the record's "The fifteenth round in game"); the game's exit code is open.**
   Package 0.1.0-lodestar.19 ran with GraceUI installed and not loaded; the marks were the tasks' own. Settled:
   the save's slot is the 32-bit field 0xAC0 into the object behind the static 0x3D709A8 (the pair search hit it
   in game, 6 then 2: the executable's lead confirmed); health is part 0 of the holder (0x190 of the player), field
   0x138, its maximum 0x13C (leads for `vitals`); position candidates in parts 13 and 4. Not settled: the lists
   (the search still takes element pairs for bounds), the falls' list (part 0 used it up).
   **The game's exit code is settled, and not ours**: the game ended with 0xC0000374 at the quit without GraceUI
   in the process, and the owner's control run with nothing injected (Engine's, WHY§556) ended the same way once
   a save was loaded. It is the game's own on that PC since 2026-11-23; the fault is in the game's teardown of its
   file system (the record has the reading of Engine's stack from the executable). The rounds go on; the README
   says the code will show.
   **The sixteenth round is reviewed (the record's "The sixteenth round in game").** It named the game's state by
   its own checks (the one of 22 fields in an object of the lead's class: 0x3D709A8 + 0xAC0), found the near list
   at the layout's place (119 elements; no fraction in every element this time), health at part 0 + 0x138 again
   (nine other fields behaved alike), and the position in part 13 from 0x70 (x, height, z). The layout now holds,
   as leads: `[item.game_state]`, `game_state.save_slot` (far), `character.parts` 0x190, `character_parts.vitals`
   0x0 and `.motion` 0x68, `vitals.hp` 0x138 and `.max_hp` 0x13C, `motion.pos` 0x70. The game's exit code at the
   quit is the game's own on the owner's PC (WHY§557 to §562); the launcher keeps it quietly (O115).
   **The seventeenth round is reviewed (the record's "The seventeenth round in game"): EldenNet's own reader read
   the world's leads right.** Through `ErBackend::world_alone` and the build's layout, 323 frames, no fault: the
   slot 6 then 2 (it keeps its number at the title: the main player's presence tells the title, the slot does
   not); the player's class at the main player's word; the health under its maximum after the hit and equal to
   it after the heal; the position moving with the walk alone; the near list sorted by distance, a character in
   every element, 8 of 12,720 elements without a distance yet. The game's state's item passed the table's checks
   in the game. The owner checked the maximum HP against the status screen: it is the number the reader read.
   **The eighteenth round is reviewed, after its rerun (the record's "The eighteenth round again, in game").** The
   survey gave a character's other fields by behaviour: handle 0x8 (u64), npc_param_id 0x60, model 0x64 (the
   kind's number over 10,000), entity_id 0x1E8, team 0x6C, on_screen 0x1C4 bit 4, dead 0x1C6 bit 0 (bit 1 and
   0x53B bit 4 behave alike). In the layout as leads (engine e816200). Open: chr_type (0x68 or 0x40), block_id (0x70,
   0xC or the moving 0x38). The first run lost its fields to empty passes at the quit (mine): a summary recomputed
   every pass must not be replaced by a pass that saw little, and a case must end as a real run ends.
   **The owner's progress document** (asked of Lodestar by name, 2026-11-27): an artifact of the owner's,
   private to them, titled "EldenNet Groundwork" (find it with the artifacts tools by that title; its link is
   not kept in the repository). It explains what a Skyrim mod stands on (SKSE, the Address Library,
   CommonLibSSE, Papyrus) and what Elden Ring and EldenNet have in their place, and carries two tracks: A, the
   game's parts and what we know of each; B, every field the reader's catalogue names (97) with its place and
   status. The page holds its own data as two JSON blocks, one row a line (`needs`, from roles.cpp and the
   build's layout; `parts`), which a small script in the page renders: to refresh it, read the artifact, change
   the rows whose status moved and the header's stamp, add a line under "Changes to this page", sweep the page
   by hand, and publish the edit. Our labels and the layout's own numbers only; nothing of the game, of other
   projects' code or of the owner's character. Refresh it after every round's review.
   **The body's two runs, reviewed** (2026-12-12; the record's "The body's two runs"; plan 15 twice). Both
   tapes passed the check at once (16,009,168 and 15,266,122 bytes, K130). **A quest's body is a character of
   its own**: another entity id (one above the NPC's) and another NPC param id, dead bit clear, full health,
   with an act of another kind offered at it; the NPC herself is no longer near. So the dead mark does not tell
   such a death: the body's ids, the kind of act offered, or the quest's flags do (the answer for K73 and K76,
   sent in 174). The living run gave a third NPC for the talk record (eight lines). Both uploads are deleted
   (O111). **Next**: the round with EldenNet's own reader on the talk record (K155), built once Engine has
   named the rows' labels.
   **The thirty-second round's run, reviewed** (2026-12-11; the record's "The thirty-second round in game";
   the owner's upload of plan 14). Thirteen marks of thirteen; the checker passed the tape at the first run
   (the writer's order of K115 held); 5,082 looks at 20.8 a second; plan 14's tape is 32,786,737 bytes (K130).
   **The talk record held a second round and by two readers in one run** (the tape's kept fields and the watch
   through the pointer agree in every value and count), in all four talks, subtitles on or off: the speaker's
   handle at +0x4C0, who spoke last at +0x4C8, the line's number at +0x4D0 (it names the line: the same NPC
   saying the same had the same numbers), a fade at +0x4E0. Part 10 +0x28 names the player through each talk;
   the offer to talk held a third round; the spirits stood in `handle_a`'s table a second round; `close_by`
   works. The owner's answers: heard in every talk, no list open at a press, the spirits
   followed and vanished on the way out, no stutter. Engine ruled (K155): layout rows as leads (sent in 173),
   the next round with EldenNet's own reader on the talk record, the speaker's NPC param id beside each line
   number and one talk with subtitles off; the devkit's check waits for its text read (S7.11.d). The round's
   upload is deleted (O111). **The body's run changed shape** (the owner's idea,
   2026-12-11; Engine told in message 171): `body.cmd` twice with the package as it stands, once on a new
   character by the quest's NPC alive, once on the usual character by her body; compared by entity id and NPC
   param id. So two more uploads come, both plan 15; each tape's size is told apart. The owner is asked to keep
   the new character out of the quest's castle and to leave the NPC's father unspoken to until the files are
   read. **Next**: Engine's ruling on layout rows for the talk record and on its own reader's round; the
   devkit's check of the line's numbers on the owner's PC; the two body runs' review and the answer for K73
   and K76. The round's upload is kept until Engine has the review, then deleted (O111).

   **The thirty-fourth round's run, reviewed** (2026-12-19; the record's "The thirty-fourth round in game"). The
   tape passed its check at the first run; all eight marks; the game's own end after its window closed. Augur
   told the three talks and their eight lines as 22 events and nothing else, each within two tenths of a second
   of the watch and the tape, at 29 microseconds a step. The three leads held by the reader through the layout
   and by the tape in one run: the fade is a one-second count-down after a talk's end; the offer's kind, its
   shown number and the character at hand change together and name the right NPC; the speaker's speech part
   names the main player for the talk's length. Proposed to Engine: six fields confirmed, and the order of a
   talk's end and its last line's end in one step to settle. The upload was deleted on 2026-12-19, once Engine
   had the review (O111); notes of places and timing alone are kept, outside every checkout. The owner's answers (2026-12-19): no stutter; each NPC's own menu opened after its lines
   and was closed. The menus' number has no bit for an NPC's menu (I had read its silence as "no list"); the
   tape has candidates for it between the record's rest and the offer's return (flags in the menus' object, a
   number in the HUD's object), leads for a later round. Augur's talk end comes when the lines end, before
   that menu; the offer's return is when the player is free.

   **Engine's K211 (2026-12-19), and what landed for it** (`feat/lodestar` a5cd60ce; the record's "Six fields
   confirmed, the catalogue's eighteenth and nineteenth Items, and the order within one step"). The six fields
   are confirmed. `speech_a` and `speech_b` are optional Items of the catalogue (nineteen Items), and the
   snapshot's `ui` carries the offer as three optional values, filled by the backend from the two Items alone;
   Engine builds the commit that reads them. A step's events go closes innermost first, opens outermost first:
   the probe's one rule for a line became two, either side of the talk rules' priority. The offer is now read in
   every plan wherever the table places its statics (told to Engine, in the record, and to the owner in round
   35's README). Engine keeps "free again at the offer's return" as its own item. **Next: round 35** (plan 18,
   package 45), K211's fourth point: the game's menus by family (an NPC's own menu, a page of it, a shop, the
   main menu, the map), each held ten seconds between two marks and read by two readers: the reader, through
   fifteen lead rows of the layout that the thirty-fourth round's tape suggested (in the menus' object, in three
   objects behind its words, and one number of the HUD's object in a class of its own, `hud_leads`), and the
   tape, which reads those objects at every look. The round also tells the talk's second end itself, as a row
   of its own (`talk_free`) at the offer's return, beside Augur's end at the record's rest. Engine reads its
   README before the owner gets the package. Keyboard and mouse only.

   **The thirty-fifth round, built** (2026-12-19; package 0.1.0-lodestar.45, `feat/lodestar` at 4fd2b80e; plan
   18 "the families" by `read.cmd`; report schema 36; the record's "What was changed for the thirty-fifth
   round"). Checked on every toolchain; Engine read its README (K237, a go) and the package went to the owner
   on 2026-12-19, with one clause in the message beside it (an entry that starts more talk: take the first that
   shows a page and say its position). Not yet run by the owner when this was written.
   **The thirty-sixth round, built** (2026-12-19; package 0.1.0-lodestar.46, `feat/lodestar` at 999209f3; plan
   19 "the foes watch" by `read.cmd`; report schema 37; the record's "What was changed for the thirty-sixth
   round"). Passive (O220): no tasks, no marks, no time limit; the owner plays, and the reader looks five times
   a second through the HUD's object and what hangs one word behind it for the near characters' handles,
   addresses and entity numbers, with the tape's text rule over every kept word; 208 flags once a second (the
   bars sheet's and, by Engine's K246 and K250, the world's: 110 to 112, 118, 300 to 399); places, episodes with
   the round's own outcome, each flag's changes; the time between looks (K243). Checked whole on every
   toolchain, with one Debug case that failed once and passes alone (the launcher's drift, a finding for
   later). Engine read the README (K260, a go; one line rewrapped, `feat/lodestar` at f0e6fba8, the binaries
   those checked at 999209f3) and the package went to the owner on 2026-12-19 as "RUN THIS ONE", beside round
   35's, which was still not run. The fake game's selftest race is mended. **Lodestar's next item on
   `feat/lodestar`** (K260): the launcher's pace in the fake cases keeps to its own schedule (the n-th mark at
   n times the pace from the start), checked by the events and camera cases in Debug several times in a row.
   The world flags' rows, with the owner's chat answers beside them, go to Engine for Lore's W2.
   **When round 36 comes back**: lint the report; read the places first (a place that names a character in
   many episodes with health that falls is a bar); match episodes to the owner's telling in the chat (which
   foes, in order, how each ended, a scene in the middle, a rest or load after: names stay in the chat); for
   each flag of the world's and each global flag, the rows of its changes beside the episodes' ends, and the
   neighbours that moved in the same moments (K250's rows that must show nothing are as weighty as the rises);
   the gap counts and the look's cost for Engine. Each evening can be one more run of the same package.
   **Round 36 is on hold since the owner's word of 2026-12-19** ("Allow pictures, hold 36"): the owner asked
   for a round that does not rest on their telling, and allowed pictures of the game's own window, taken by the
   launcher from outside the game at the round's moments, to leave the PC in the upload to the scratch folder
   alone. Package 46 is not to be run; package 47 (plan 19 with pictures) replaces it once Engine has ruled
   (Lodestar's 201 and 202; no O-number yet when this was written). Nothing of it is built before the ruling.
   **Package 47, built, checked and sent** (2026-12-20; package 0.1.0-lodestar.47, `feat/lodestar` at
   bbfe7d25; O221; Engine's K264, K268 and K270, WHY 1390; the record's "Pictures for the thirty-sixth round").
   Plan 19 as in package 46, and the launcher takes pictures of the game's own window from outside the game at
   the round's moments: a copy of the screen within the window's inside, never while another program's window
   lies over it, at most one a second, 400 and 100 MB a run, the longer side 960 pixels. Each moment's row in
   the report (schema 38) is the picture's reference: what it is about, the map block's number, the game's
   clock, the main player's health and the six nearest characters by the game's two numbers, distance and two
   bits (the owner's request of 2026-12-19; not widened further without asking, K270). Checked whole on every
   toolchain; the figures went to Engine (207) and the package to the owner as "RUN THIS ONE", replacing 46.
   Untried on a real Windows: the copy in the owner's screen mode (a blank test picture means no pictures and
   the round runs as 46 would), and whether the launcher's panel is left out of the copy.
   **Package 48, built, checked and sent** (2026-12-20; Engine's go on its README and yes to the ten points beside
   K279 in K296; sent to the owner as "RUN THIS ONE", replacing 47; package
   0.1.0-lodestar.48, `feat/lodestar` at bbc4fee1; O222; Engine's K279 and K280, WHY 1405; the record's "What was
   changed for the thirty-seventh round"). Plan 19 as before with the pictures changed: the longer side 1,920,
   no limit by the second (a floor of 100 ms), 1,200 and 300 MiB a run with the last 60 kept back; two kinds of
   moment more ("after", two seconds on from a flag's change or a bar's going; "steady", half a minute with no
   picture); no picture while the system page is up or within a second of it, and none at all where a layout
   names no such bit; the picture is of the game's drawn image; each picture's cost is in its row (schema 39).
   Checked whole on every toolchain (two single failures in the whole runs, each three of three alone, told to
   Engine in 217; the reader case's last-line check is mended in `feat/lodestar` aff45fe3, as K296 allowed). The
   owner was asked for Do not disturb before the run and for the stutter answer after it (if there is stutter,
   the one-a-second limit comes back first), and told the two fights that would help most if they come up: two
   great foes at once, and one lost to or left.
   **The thirty-seventh round came back** (2026-12-20; the record's "The thirty-seventh round in game"): 1,765 s,
   8,421 looks, 212 rows of moments, 169 pictures, clean. The great foe's pair of places held for two more great
   foes and showed the three outcomes not seen before: left, lost to ("died") and felled; 9290 ("bar_in_use")
   moves with the great bar and nothing else; "defeated" rose 2.3 s after the bar's close, its number again the
   foe's entity number. The system page's rule held (2 moments kept back, no picture deleted); no picture shows
   the Tarnished's name, a notification or an overlay. New leads: the thirteenth slot of the bars' row (one
   look, a helper); three places behind a pointer of the head at pick-ups; the bit named grace is the page
   where a level is bought. Two faults of our own reading: an episode is cut in two by a single look in which
   the list of characters reads empty or far (11 times), and the six-nearest reference misses the great foe in
   half its rows. A picture's copy cost 67 ms on average. The owner's answer (2026-12-20): "No stutter", so
   package 49 keeps package 48's picture pace. Still owed: Engine's word on the two faults.
   **The owner changed the direction of the rounds** (2026-12-20, with the Groundwork page's tiles: 55 of 116
   fields confirmed): "have we proven our pack design? can we start focusing on these: simply telling me to
   play isn't focused on anything, we may haphazardly find useful data addresses but really we should focus on
   these targets." By `roles.cpp` against the layout that day: 116 fields, 55 confirmed, 15 leads in the table,
   46 not in the table (Text 8, Params 7, Ui 12, Player 7, Combat 5, Session 5, Place 1, Camera 1). Put to
   Engine (221), not yet ruled: package 49 is not sent as another free-play round, its code stays and the
   contact sheet rides in the first focused package; then short rounds with tasks, a picture at each press,
   every target field read through the table by EldenNet's own reader: A the text and param tables at rest,
   B a great foe by the table with the combat fields, C the sheet and the settings, D the place, the camera,
   one talk and the summons and menus leads; the five Session fields need Engine's ruling, since no offline
   round can exercise them.
   **Engine ruled the focused rounds** (K301, 2026-12-20): package 49 does not go out as a free-play round; its
   code and the two rulings on round 37's faults (a close told only after two looks; each told row names the
   bars' own entities, schema 40) ride in the first focused package. Order by what the engine needs: A the
   tables; the talk-and-place part of D; B; C; the rest of D. A is checked against DataPiler's counts (job
   en-0001's figures, else a DP36 job). The Session fields are confirmed offline only. **The owner, the same
   evening**: "you can release multiple jobs within a pack by the way. it seems it's your checks and tests that
   take up most of the time." Put to Engine (223, 224), not yet ruled: package 50 carries several jobs, each its
   own start file, plan (20 to 23), tasks and output folder: 1 the tables' survey by a walker of our own (nothing
   inside either store was ever read; the reader's model is unchecked), 2 place and talk by tape, 3 the great
   foe (the bars' row through the table, the rest by tape), 4 the sheet and settings by tape; package 51 then
   confirms through the corrected table. The research for round A is in Lodestar's scratch, not in a repository.
   **Engine ruled the package of jobs** (K303, 2026-12-20), all as proposed: plans 20 to 23, each job its own
   start file, plan, tasks and output folder; no job reads another's output, and one that fails or is skipped
   stops nothing after it; the package's manifest lists every job with its hash; order: tables at rest, place
   and talk, sheet, great foe last; the owner is told the order and the sitting's whole time first. One
   verification covers the package when every job runs from the verified head and each start file passes a dry
   run in the fake game inside it; a change of code after means a new verification, a change to one start file
   a dry run of that job. A picture at each press (label "press", block version up, the reader keeps reading
   the old one, a fake-game case of its own; presses count against the cap; O222's rules unchanged). Raw
   samples of the two stores are allowed under O211 after the tape's scrub and checker, never a string byte or
   a byte of a param row's data, and nothing of them in a commit, a file or a message (a text run inside a
   param's header is a developer label: zeroed, place and length kept). All per-table rows go in the local
   report; commits and messages carry totals and the rows of the tables the engine reads. The walker shares no
   code with `readers.cpp`, or it is no second reading (WHY§614). en-0001's count of the NPC table is a second
   source only if its provenance names the run's game build. If the survey shows the reader's model wrong,
   Lodestar proposes the contract change with the figures and Engine makes it on `feat/vision` (ids never
   reused; a layout-only change stays Lodestar's). **A gapped group is never read by the snapshot path**
   (Combat, Ui, Place and Player are off today): the bars' fields are read through the layout by Lodestar's own
   watch, as `locked_on` is. The surveys must give each field's idle value (out of a fight, no throw, nothing
   hit, an empty bar slot) and `menus.screen_state`'s value on each screen met; `talk_cam_id` and
   `popup.talk_id` are typed i32 (the reader's integer sign-extends only i32).
   **Package 50, the four focused jobs, built** (`feat/lodestar` at 17fe98cc, 2026-12-21; its whole verification
   under way when this was written). Engine's order since K306: 1 the tables (plan 20), 2 the place (21), 3 the
   great foe (23), 4 the settings (22) last, because that job ends on another character; with one character only,
   its last step is to quit instead. The plans' numbers did not move, the folders did (`job3-great`,
   `job4-settings`). The rule for a job's folder is `job_folder` in en-proto's `watch.hpp`; the packer reads it
   from there and refuses a list of jobs that differs. Start files `1-tables.cmd` to `4-settings.cmd` and
   `JOBS.json` (each start file's SHA-256, plan and folder). **The dry run is the start file itself**: the four
   fake-game cases `launcher-eldennet-read-job1` to `-job4` take the launcher's and the sheet's arguments out of the
   text the packer writes. Beyond the plan: a watch of small numbers (`SmallWatch`; the report's `small_watch`) in
   job 2, since the tape makes no look where no character's name can be read, so that the title and the loading
   screen had no reader of `menus.screen_state`: three objects ten times a second, a value kept only below 32 or
   all ones, which no letter is. The two stores have no tape at all: job 1 keeps the walker's scrubbed samples
   only. In the fake game the survey finds the two invented stores whole and both passes alike; a press under the
   menus' system page has no picture. The old container was lost on 2026-12-21 with its build trees and scripts;
   nothing of the work was, but the scripts were written anew.
   **Package 50 went to the owner on 2026-12-22**, built from 6ba85482: 17fe98cc's code, then the README and one
   test-only fix (the foes case checks the named rows, which schema 40 had added). SHA-256 81b0a3b3...; 22 files
   and four jobs checked against their hashes. GCC 57 of 57; lint clean; clang-cl Release and Debug, 10 unit
   suites and 18 checks each; the fake game 146 of 146 in Release and 44 of 44 in Debug; Clang, and ASan with
   UBSan, 6 of 6 each; no warnings. GraceUI's own cases are not among them. The build without
   the probe and MinGW ended after it went, both clean: no warnings, 10 unit suites each under Wine, and 18 and 17
   checks (`eldennet_dll_checks` is clang-cl's alone; MinGW's `en_gal_tests` has 288 cases against 303, the guarded
   copy's 15 left out as always). So the whole verification of 6ba85482 has passed. Not yet run by the owner.
   **When a package goes out** (K314, 2026-12-22, replacing K310's condition; the owner the same night: "okay do
   what's best to speed things up but proper data gathering and research is still priority, so don't do anything
   that deteriorates the packs and the chance of getting the data we need"): once every check that bears on the
   program the owner runs has passed (GCC, lint, clang-cl Release with its units and the whole fake-game suite,
   Clang, ASan and UBSan, clang-cl Debug with its cases, the package's hashes and `JOBS.json`). The build without
   the probe and MinGW may end while the owner plays; if one of them fails, Engine and the owner are told at once,
   and whether it bears on data being gathered. The commit in the package is the one the checks ran on, a later
   change to the README or the harness is named, and a head is merged only when all of it has passed. After package
   50: the cause of `en_tools_tests`' half hour in the slow trees (figures to Engine first), the verification
   script under `tools/`, and a job as a data file, whose form Engine accepted with four additions (K315):
   [JOB-FILES.md](JOB-FILES.md).
   **Packages 50 to 52 came back, and package 53 is with the owner** (2026-12-22 and 23): what the thirty-eighth,
   thirty-ninth and fortieth rounds showed is in the record (`docs/ops/probes/2026-11-22-l5.md`), and the places are in
   the layout with a word on each. Package 53 is built from 862d1459 (label lodestar.53): the names by EldenNet's own
   reader, the place by the tables' rows near the player, the smith's lines by the talk's rows; and a hold and hits of
   several kinds on tape. When its files come back: the distance to the nearest row of each kind at every press goes to
   Engine, who sets the reach by it (K439); `NpcParam.name_id`, the text store and `reaction.reels` may turn from leads
   to confirmed. The numbers of the smith's lines and of the Tarnished's letters stay on the owner's PC and in my
   scratch folder: in no commit and no message (K397, K446).
   **Package 49, written; its whole verification under way when this was written** (`feat/lodestar` at
   2606dd7e, 2026-12-20): the contact sheet as below (`eldennet-engine foes-sheet`, compiled only where the probe
   option is on; the pictures' name rule now en-proto's `shot_parts`, one function for the launcher and the
   sheet); a new fake-game case, `launcher-eldennet-read-foes-held`, for "taken, then deleted" end to end (the
   fake game raises the system page whenever a new picture is there, `--system-on-file`); the console's own line
   for a layout that names no system bit (`kLookBlind`). Its README is written for the thirty-eighth round and
   is to be gone over once the thirty-seventh has come back; Engine reads it before the owner gets the package.
   The spike for a capture of the window alone is allowed after round 37, as a second test picture only, on
   Engine's six conditions (K296, 4): nothing into the game's process or to its window; pointer and border off
   where the system allows; the owner's system asked in chat and never written; the pinned SDK's headers first,
   a new dependency to Engine first; the four unknowns are its report; the build figures stay LIKELY until
   checked on Microsoft's pages.
   Checked on Microsoft's pages on 2026-12-20 (the owner allowed the host for this): the capture session and
   item from 10.0.17134; the interop's call that makes an item for a window from build 18362; the pointer's
   switch from 10.0.19041; the border's switch from 10.0.20348. The pinned SDK carries the capture interop and
   Direct3D interop headers and the C++/WinRT ones: no new dependency for clang-cl. Open still: MinGW's
   headers, the border on the owner's system (chat only), a blank first frame, exclusive full screen.
   **The contact sheet's ruling** (the owner's "Propose contact sheet", 2026-12-20; Engine's K289, WHY
   1426): one static page a run, written by a pure command of the command-line tool from the report's moment
   rows and the pictures folder's names, called by read.cmd after the launcher ends; beside the report under a
   fixed name, never in the pictures folder; links relative and only to names that pass the launcher's own
   name rule (others left out and counted); no script, no outside resource; it stays on the PC. Compiled only
   where the probe option is on if the tool's target can see it cheaply; else tell Engine. Also with Engine
   (217): a spike for a capture of the window alone (K279, 4 iii), proposed as a second test picture.
   **The tests' pace since K260** (`feat/lodestar` 809a68af, feffd712, 380bb2b2, cec6b9d9, bbfe7d25; tests only,
   a round the tester runs has none): a paced task counts from when the one before was due; `--read-pace-ms`
   adds milliseconds to every paced task and every paced case asks for 100 (marks 8.1 s apart, what the cases
   were timed for); the launcher's loop wakes when the paced task is due; the tour case alone runs at 9.1 s
   tasks, because its last verdict counts eight once-a-second calls in a span. The whole Release set found each
   of these in turn: a change to what every case shares is checked on every case before its head is named.
   **When round 36 comes back with pictures**: unpack into a folder of its own in the scratchpad, outside every
   checkout; lint the report; the pictures are looked at by Lodestar alone, by no other model or service, and
   deleted with the folder when the review is done. Records and messages keep to times, counts and our own
   labels: no game text from a picture, and nothing of the owner's that a picture shows (an overlay's drawing,
   a notification, the Tarnished's name). Read each picture beside its row in the report (the same time and
   label), then go on as the paragraph above says. Engine merges `feat/lodestar` into `feat/engine` after its
   own full check, once the files read well.
   **Round 36 came back** (2026-12-20; the record's "The thirty-sixth round in game"): the great foe's bar is
   found as a lead (the HUD's head, 7064 with 23544, the ninth of a row of bar slots 296 apart whose first two
   are ordinary enemies' bars), and its row's three flags in the bars sheet rose as the sheet says; the 104
   world flags showed nothing. The pictures worked on a real Windows and matched their rows. Open with Engine
   (Lodestar's 209): the cover walk does not see the system's own notifications; no picture while the system
   page stands (it shows the Tarnished's name); a larger picture by the owner's word; a second picture two
   seconds after a flag's change or a bar's going. In doubt since this round: the bit named grace (0x1000),
   and `menus.menu_up`. Next in game: two great foes at once, and one left or lost to. Engine merges
   `feat/lodestar` bbfe7d25 after its own full check.
   **Steady pictures** (the owner, 2026-12-20, "Add steady pictures"): besides the moments, one picture every
   30 seconds of play. Its shape is with Engine (Lodestar's 210: a label "steady", 30 s after the last picture
   of any kind, 240 a run at most, never while the system bit stands; no O-number yet when this was written).
   Package 48 carries it with the rulings on 209; nothing of it is built before Engine rules.
   **The one-a-second limit is lifted by the owner** (2026-12-20: "lift that limit, the base game runs at 60 FPS
   so we should be able to take pictures more often if needed"). Proposed to Engine in its place (Lodestar's
   211): a picture for every moment told (five a second at most), a floor of 100 ms as a guard, and the run's
   totals at 1,200 pictures and 300 MB. With Engine like the rest; nothing is built before the ruling.
   **Round 35 came back** (2026-12-19; the record's "The thirty-fifth round in game"): the menus' number tells
   the families by the reader; the thirty-fourth round's "no bit for an NPC's menu" was the tape's text rule
   and is withdrawn; `menus.lead_d`, `menus.lead_e` and the HUD's lead are the leads worth keeping. Review
   scripts lay the tape's listed runs over its fields before a field's nothing is read as the game's. A lesson
   of that round's checking: nothing is run in a build folder while a suite uses it (a re-run's prefix set-up
   failed two cases in flight).

   **The thirty-fourth round, built and with the owner** (2026-12-19; package 0.1.0-lodestar.44, built at
   engine d6fa97d9, head 8ddeefde; plan 17 "the talk as events" by `read.cmd`; report schema 35; the record's
   "What was changed for the thirty-fourth round"; Engine's K192 (b) and K196). Short: the thirty-third round's
   three talks and eight marks. The probe steps an Augur of its own on the reader's thread, over a snapshot made
   from each frame, and the report tells each talk's start and end and each line's as events against the marks;
   the reader also reads three leads through the layout (the record's fade, whom the speaker speaks to, the
   offer to talk) so each can be confirmed or dropped. Before it, 632d3378 and 97882eab: the four fields of
   the talk record confirmed and the seventeenth Item (the record's section of that name). Engine read the README (K208, a go as it stands) and the package went to
   the owner as the one to run. **Next**: the owner's upload and its review, with three questions afterwards: was the
   offer to talk on screen by the smith, did a list of choices open, did the game stutter. Not merged yet:
   Engine's head into `feat/lodestar`.

   **The thirty-third round's run, reviewed** (2026-12-18; the record's "The thirty-third round in game"). The
   tape passed its check at the first run; all eight marks; a clean end. EldenNet's own reader reached the talk
   record through the layout's rows in every frame from the first mark on, and reader, watch and tape hold the
   same eight lines with the same speakers; every line has its speaker's entity id and NPC param id; the talk
   without subtitles reads as the others. A line's number is an id (round numbers per conversation, then by
   one), all ones outside a talk. Proposed to Engine: the four fields confirmed, and the seventeenth Item. The
   upload is deleted (O111). **Next**: Engine's ruling on the fields and on the next round.

   **The thirty-third round, built and with the owner** (2026-12-12; package 0.1.0-lodestar.43, built at engine
   7e3a0140 on the merge of Engine's 3bc420ba; plan 16 "the reader" by `read.cmd`; report schema 34, tape schema 2;
   the record's "What was changed for the thirty-third round"; Engine's K155, K158, K159, K163, K169). EldenNet's
   own reader reads the game's talk record through the layout's rows (leads), the static's address from the
   layout's own item; the world's frame comes ten times a second in this plan, with its own cost in the report;
   the report tells each pair of line number and speaker with the speaker's entity id and NPC param id. Three
   talks in the Roundtable Hold, one without subtitles; the tape and the watch as second and third readers.
   **When the files come**: `tape.py check` first; then hold the reader's `talk_lines` against the watch's fields
   and the tape's record (the report does not compare them), the line numbers against the last round's for the
   same NPCs, and read the frames' cost (K163: if ten times the bytes shows in the frame times, split the rates in
   the next plan). Delete the upload when the review is with Engine (O111).

   **The thirty-second round, built and with the owner** (2026-12-11; Engine read its README and said go, K145;
   package 0.1.0-lodestar.42, built at engine d51dd8bb: 7cacc306 with two wordings of the README that K145
   asked for; plan 14 "the lines" by `read.cmd`,
   plan 15 "the body" by `body.cmd`; report schema 33, tape schema 2; engine 7cacc306; the record's "What was
   changed for the thirty-second round"; Engine's K115, K117, K119, K123, K130). The thirty-first round's tape
   with the game's talk record in it, and a run of its own for the body a quest leaves. **The writer mended**
   (K115, 1b): the address record and the hold move before the sparing rule; a unit test moves an object that
   points into its former page; the checker is unchanged. An alias stands only for a reading as wide, as deep
   and as often read. **The talk record**: a `kBehind` root on `talk_world` +0x40 at every look, its four fields
   kept by name; part 10 and part 16 of the character at hand and the first handles of `handle_a` kept by name;
   the older root behind `speech_b` +0x148 is gone. The offsets are constants of `probe_read.cpp`, leads of one
   round each, no layout rows yet. **The watch behind one pointer** (K119, A): `FieldWatch::Field::via`, read
   once a look through the guarded reader, no value and no retry where it leads nowhere (`no_way_looks`); eleven
   fields watched ten times a second with values and times. **Within three metres** (K119, B): `close_by` in the
   report's world block, four rows a span, the character at hand (distance -1) always among them. **The body's
   run** (K119, C; K130): plan 15 is plan 14's whole reading, tape included, over two stands of fifteen seconds
   on another character of the owner's; four marks; its files have the round's names, so each run is sent before
   the other starts. The owner's word closed the game's error code at quitting: the game's own end (WHY§1213).
   Verified: clang-cl Release 0 warnings, the fake-game suite 139 of 139, MinGW, ASan and Debug (17 of 17) clean;
   clang and GCC 55 of 56 on a Python check that still named schema 32, mended and passed after. The thirty-first round's upload, the tape's copy and what was derived from it are deleted
   (O111). **When the uploads come** (two, one a run; plan 15's tape size is told apart, K130): `tape.py check`
   first on each. The round: the talk record a second time (the watch's line numbers and their times against
   the tape; the speaker's handle against the NPC's own; part 10 +0x28 against the player's handle), the
   spirits in `handle_a`'s table, the pace. The body's run: the rows of `close_by` in the spans 1 and 3 and the
   tape's near list and slots: is the body the quest's character itself with its dead bit, a character of its
   own, or none; does the game offer anything at it (`speech_a` +0x2C, `speech_b` +0x148). That answer goes to
   Engine (K73, K76). Then the owner's page, the record's "in game" section, log drafts. After a second
   reading: layout rows for what held twice, and Engine's devkit check of the line numbers (yes or no and
   counts only).
   **The thirty-first round, reviewed** (2026-12-11; the record's "The thirty-first round in game"). Fifteen
   marks of fifteen; the tape whole, 5,740 looks at twenty a second (eight in the thirtieth), no stutter seen.
   **The checker refused the tape** for two spared words in one target in the look it moved (the writer runs
   the rule before it moves the target's hold: ours); by Engine's K115 a copy with the two words taken out
   passed the unchanged checker and was read, the original deleted. **Found, as leads** (one round): the
   game's talk record behind `talk_world` +0x40: the speaker's handle and area at +0x4C0, **the number of the
   line being spoken at +0x4D0** (up by one a line), the last speaker at +0x4C8, subtitles on or off; in the
   speaker's part 10, +0x28 **the handle of whom it speaks to** (the player's) and +0x18 three bytes of talk,
   the first dipping at each new line; `handle_a` is a table of characters by handle (0x90 a record, the
   player's first), in which a spirit stands while it exists. **Confirmed a second time**: `speech_b` +0x148
   (the character the talk is offered with, through both waits with no talk) and `speech_a` +0x2C. The asking:
   2 in 100 copies put a question to Windows, none failed after; rule (a) does nearly all of it. **The game's
   end**: the round left as built, and the game still ended in error 18 s later (0xC0000005 this time, a game
   thread, in ntdll; no error box): Engine's, K115 (our exit-time destructors first, then a round with the tape
   off, then baselines with `--vanilla-offline` and GraceUI alone). **Next, in this order**: wait for Engine's
   commit; merge feat/engine; the writer's fix (K115 1b: drop the old hold before the rule, with its unit
   test); drop the older root behind `speech_b` so that the hand's own 8 KiB is read all the time; name the
   talk record's fields, part 10's two and the table of characters in the catalogue and the layout as leads,
   and have the reader watch them by itself; then the round with the tape off, which confirms them a second
   time. The upload (`up31`: the report and the logs; `up31c`: the tape's copy) goes when that round is built
   (O111). Still open with the owner: the body a quest leaves.
   **The thirty-first round, built and with the owner** (2026-12-11; Engine read its README and said go, K107;
   sent that day; package 0.1.0-lodestar.41, plan 13 "the
   speaker's tape", report schema 32, tape schema 2, engine a53003ee; the record's "What was changed for the
   thirty-first round"; Engine's K86 (WHY§1163), K88, K89). The thirtieth round's tape with three changes.
   **The speaker**: a fifth slot (`Tape::kHandSlot`) follows `speech_b` +0x148 and holds its character through
   the talk, with 8 KiB of it and every part; a negative distance seats first in the near slots. **The asking**:
   one question a region a step always; for the tape's copies an answer serves a second (a trial, Engine's
   ruling 1b, the README says its risk); all counted. **The leaving**: once the game's window has stood and is
   gone (two looks a tenth of a second apart) the round writes its last files, sets `Shell::round_left`, all
   four threads (T1, T2, T10, T11) only sleep, and bit 30 of the gathered word (`kGatherLeft`) tells the
   launcher, which logs `round left`; in place of a tape thread that allocates nothing (a probe build's
   operator new takes a heap of the DLL's own; the tape's calls are counted instead). Also: the summon stretch
   three steps deep, the speech fields kept by name, the lead `handle_a` (id 1025) at every look. Tasks: the
   four talks, two prompts with no talk (marks 10, 11), the spirits. The body a quest leaves (K73, K76) is NOT
   in it: the owner had not answered. Verified: clang-cl Release 0 warnings, the fake-game suite 137 of 137, clang, MinGW, GCC and ASan clean; the
   Debug build's menus and camera cases failed once on timing checks and passed alone after (not explained;
   Engine told, 161). The thirtieth round's upload and what was derived from it are
   deleted (O111). **When the upload comes**: `tape.py check` first; the launcher's log for `round left` and
   the exit code (0xC0000374 again with all asleep: tell Engine, who rules); the report's cost (questions,
   answers again, looks a second: would one question a step alone have reached thirty?); then offline: the
   speaker's object and parts through the four talks, the prompt's second reading over marks 10 and 11, the
   summon list a step further, `handle_a`; then the owner's page, the record's "in game" section, log drafts
   to Engine. Engine's harness line (`load_rose_by`) is already in, taken by hand; the merge of feat/engine (the crop and
   the rest) follows the package.
   **The thirtieth round, reviewed** (2026-12-11; the record's "The thirtieth round in game"). Fifteen marks of
   fifteen, 357 s, no fault of the reader; the game ended with 0xC0000374 after its window had gone, the second
   round running, both with a tape, not explained. The tape: 3.9 MiB, 2,338 looks, `tape.py check` passes. **The
   asking is the slow half in the game**: 1.17 ms a question to Windows about a page against microseconds a
   copy (the reverse of Wine), so the tape made 8 to 9 looks a second, not thirty. **Found**: `speech_a` +0x2C
   holds a number while a talk is offered and all ones when not; `speech_b` +0x148 points at the character it
   is offered with (the two NPCs' own objects, eight changes of eight). A talk begins when the prompt goes and
   the player does not walk on, and ends with the menus' closing sign (+0x10, +0x18, +0x20, +0x394), subtitles
   on or off, four talks of four. `speech_d` +0xEC4, +0xF08, +0xF18 step with each line of voice (and three
   times outside a talk): the store of streamed sound, a lead. Part 16 +0x168 is up while moving or talking, no
   more. No single field marks a talk alone. **The field of view (K74) is answered**: `fov` is the whole vertical
   angle in radians; the edge presses agree within the smith's width. **The spirits (K27)**: the stretch's
   counts change with the reader's reading; the handles are not in what the tape followed, the spirits never in
   the near list; one handle lay in the object of the unnamed static 0x3D71208 at +0x528, a lead. **Our fault**:
   the near list's distance reads −1 for the character at hand, the seating rule took that for none, and the
   NPC spoken to had no slot in any talk. **The next tape** (to Engine, then the owner): the page's answer kept
   for a short while; the prompt's character seated first and held through the talk; the summon list a step
   further; that static at every look; the body left by a quest (K73, K76); and a look at the exit code. The
   upload (`up30`) and `r30/offline/out` stay in scratch until the next round is built, then go (O111).
   **The thirtieth round, built and with the owner** (2026-12-07; package 0.1.0-lodestar.40, plan 12 "the
   narrow tape", report schema 31, tape schema 2, engine 920c981b; the record's "What was changed for the
   thirtieth round"; Engine's K81 to K84, WHY§1146, WHY§1153 to WHY§1155). No voice plan beside
   it: the tape is the round. 26 tasks, 15 marks: four talks (the smith and the second NPC, subtitles on, then
   off), the smith cut in half by a side edge and by the top or bottom edge (K74; the owner says which), then
   the spirits as before. At every step of the reader (thirty a second): the menus' object, `talk_world`, the
   summon stretch, the view, the player with parts 16 and 18 and its position, the five speech leads (statics
   1020 to 1024) and four slots for the nearest characters; the rest in turn. Three faults found and mended
   before the run: a restless field was dropped for good (now sampled every tenth look and once at rest, named
   fields never noise), the slots could stay with the characters met at the load (the two nearest always
   seated), and the pace gave fifteen looks a second (now thirty). The text rule spares pointers and named
   fields (K81, K82). Verified on every toolchain (136 of 136; Debug 14 of 14). The twenty-ninth round's upload,
   its derived files and the copy of the executable are deleted (O111). **When the upload comes**: `tape.py
   check` and `tape.py spared` first, then offline: the spirits' second reading, the field of view from the
   view and the smith's position at marks 10 and 11, the speech leads through the four talks, the two halves'
   times (asking and copying) for Engine; then the owner's page, the record's "in game" section, log drafts to
   Engine, and Engine's harness change with the next merge of feat/engine. **After it**, asked of the owner
   first: a body left by a quest (K73, K76).
   **The twenty-ninth round, reviewed** (2026-12-07; the record's "The twenty-ninth round in game"; engine
   2846461 for the checker): fifteen marks of fifteen, 388 s, no fault of the reader; the game ended with
   0xC0000374 after its window had gone, another code than before and not explained. The tape: 81 MiB, 2,014
   looks, 16,384 targets, ended in order. `tape.py check` refused it for 117 runs, every one over a field given
   up as noise (a mixture of two looks in the checker's rebuilt bytes, never in the game); the checker now
   counts those as `mixed` and passes. **The text rule is too wide**: it took runs of the far-eastern kind out
   of 7,207 targets, most of them pointers and numbers, and with them `summon_list` and `summon_groups` after
   the loading screens and `view.fov` in every reading, so the spirits' second reading (K27) and the field of
   view on foot could not be had from this tape; the near characters' records held the first 48 only, the
   summoned not among them. The reader's own reading of the spirits fits the owner's account in time for the
   third round running. In the menus' object every talk's end shows (0x10, 0x18, 0x20 and 0x394 for about a
   second, five talks of five), and the subtitles' start shows only with the subtitles on (0x20F0, 0x3030,
   noise at 0x1D98 and 0x1E30). **No sign of speech without subtitles** in the eight targets read at every
   look; the rest came round once in 20 s, and from those single readings come the leads: a word in the
   player's part 16 (0x168) and behind part 18 that reads one higher in a talk, and the objects behind the
   statics at 0x3D75498, 0x3D75558, 0x3D6D2E8, 0x3D8B348 and 0x3D8B4A0. **The next tape**: the rule leaves
   alone a pointer into readable memory and the fields the layout names as numbers; those leads and the menus'
   object at every look and far fewer targets; the summoned always among the near characters' records; then
   the tasks Engine asked for (the field of view by the picture's edge, K74; a body left by a quest, K73 and
   K76), each put to the owner first. The upload (`up29` in the scratch folder) and what was derived from it
   (`r29/offline`) stay in scratch until the next round is built, then go (O111); the copy in `exe` likewise.
   **The twenty-ninth round** (package 0.1.0-lodestar.39, plan 11 "the tape", report schema 30, engine 2b0a12a
   on Engine's 06dc8145; the record's "What was changed for the twenty-ninth round"; O211, WHY§1105, WHY§1106;
   Engine's read K36, WHY§1112 to WHY§1116): the owner's words of 2026-12-06 set the level ("read or write
   without limits", "5x higher", "values too"); read-only towards the game stands, and the values stay in the
   report and the tape, between the owner's PC and the scratch folder. Plan 10's whole round again with the
   tasks' words mended, and beside it the tape (`TapeSeek`, `probe\lodestar-tape.bin`, 512 MiB at most):
   capture only, every comparison made offline afterwards. From the save's loading: the menus' object, four
   leads found offline in the executable (`talk_world`, `sound_world`, `sound`, `lips`; statics 1016 to 1019,
   status lead), the summon stretch, the player and its parts and every static the round saw, pointers
   followed. The reader asks first (WHY§370), so the tape paces itself by the measured cost of a reading: the
   core roots at every look, the rest in turn in two rings, and each look lists what it read. Every copy is
   cleaned of text, the character's name and the account id before it is compared or written; the first 30
   seconds are held in memory and begun again if the account id is met; a run of text goes whole, from zero to
   zero (K36). **When the upload comes**: run `python3 -I tools/tape/tape.py check` on the tape before
   anything else reads it; look at `account_look` and `accounts_late` in the report; then the offline work, in
   scratch only: which fields move with a talk and with its subtitle off, who is spoken to (the near ids are
   on the tape), where a line lies (the runs' places and lengths), and the spirits' second reading by a
   decoder written apart from the reader that finds them by the near characters' handles and addresses and not
   by the layout's offsets (Engine's K27: agreement at every look with a spirit, a summon and a dismissal
   seen). Nothing of the tape goes into a file of ours or a message: places, counts and our labels only.
   **The twenty-eighth round, reviewed** (2026-12-06; the record's "The twenty-eighth round in game"): fifteen
   marks of fifteen, 404 s, no fault. The spirits are read by the reader through the layout (251 looks of 252,
   none refused): two of type 5 in the first two slots and `summon_count` 3 in exactly the looks with them
   out; the one at the list's start is not the main player (far from it in the Hold, near in the open world;
   by the look of it the mount). `subtitle_talk` reads 0, 3 and 1 through the layout as two other paths do.
   No sign of a talk that does not hang on the subtitles was found, and the round could not have found one:
   `talk_sign` had the talks without subtitles on its "without" side, and `marked` lost every fit to two
   stands with a menu or a list in their window (strict fits do not bear a tester's timing). Who is spoken
   to: twelve whole fields of the vitals part, none an id of a near character; the tester walked between the
   NPCs, so they may be the place's. The line's text is not placed; lead: runs laid end to end behind the
   menus' 0x8 then 0x10, seen for a moment in two talks with subtitles. Owed for the next round: sides from
   the game's own signals and fits that bear a few disagreeing looks, with counts; the twelve fields followed
   one step; that block read at every look of a talk; and first, offline (O111), a look in the executable for
   the game's objects of talk and voice, which are not among the twelve named ones. Engine rules on what
   the round confirms (`summon_list`, `summon_count`, the slots, `subtitle_talk` proposed).
   **The twenty-eighth round** (package 0.1.0-lodestar.38, plan 10 "the voice", report schema 29, engine
   4348854 on Engine's 6f2c947; the record's "What was changed for the twenty-eighth round"; WHY§1005): agreed
   by the owner on 2026-12-05, four answers. One spot in the Roundtable Hold, five talks with two marks each
   and nothing timed (the smith, the second NPC, the smith; then both with the subtitles off), a stand after
   each; then the spirit's spot without, with and without. New: the follow (`FollowSeek`: twice a second the
   named objects, the main player and its parts; what goes with the subtitle, counted on through the talks
   without subtitles; who is spoken to as a whole field with one value per talk and the kind of id it is),
   the search for text between the marks of a talk without subtitles and a longer read (2 KiB) where a copy's
   end cut a run, the spirits by the reader through the layout (`summon_list`, `summon_groups`,
   `summon_count`; read only where asked, guarded and bounded: Engine's two conditions), the subtitles' two
   states through the layout. The invader is dropped. Built and verified 2026-12-05. Engine read the README
   whole and ruled the four points where the build is not word for word the owner's yes as within it, told and
   not asked again (WHY§1032 to §1034). Run by the owner on 2026-12-06 (reviewed: above). What was asked of the run: is there a place that reads "on" in the
   two talks without subtitles and "off" in the stands (`follow_candidates`); does a `partner` fit carry a
   kind of id; do the summons' counts and kinds agree with the twenty-seventh round; did a longer read give
   a line's length. Ask the owner in the chat: one spot without walking? the NPC heard in both talks without
   subtitles? a list or a menu opened? both spirits there and gone?
   **The twenty-seventh round, reviewed** (2026-12-05; the record's "The twenty-seventh round in game"): twelve
   marks of twelve. The open kinds' 0x20 follows a talk's subtitle: it never stood in the talk held with the
   subtitles off. The menus' 0x90 is four bytes of state (0x92 mirrors 0x20; 0x93 did the same for a line of
   an event outside a talk), not who is spoken to. The spirits are found as a lead: the manager's 0x10FC8 and
   0x10FE0 read 2 and 3 in exactly the looks with them out, at one spot, and the object behind 0x10FA8 then
   lists two more characters of type 5 at 0x140 and 0x150. The invader is not placed: leads at 0x1E6C8 to
   0x1E6E8 of the manager and a second entry in the set of players from the arrival in its area. Who is spoken
   to: 20 whole fields in the main player and its part 0xD, not told apart from the place. The line's text is
   not placed: 256 bytes are too short for it (four places behind the menus' 0x8F8 were cut in every
   sighting). Owed for the next round: a longer read at a place of text that a copy's end cut; the values at
   the leads for who is spoken to, matched in memory with the near characters' ids, with the two NPCs side by
   side if the owner can; the invader's five words followed; the `talking` pattern by the watch's times and
   not by fixed windows; the owner's answers (the third talk's voice, the prayer's subtitle, how many spirits
   the ashes call, the second NPC, the subtitles turned on again).
   **The twenty-seventh round** (package 0.1.0-lodestar.37, plan 9, engine 6411bca; the record's "What was
   changed for the twenty-seventh round"; WHY§966): three talks with two NPCs in the Roundtable Hold, the last
   with the subtitles off, each with a stand after it; a spirit set against two stands at its own spot, an NPC
   invader against a stand outside its church. New: the talk's watch (the menus' 0x90 by value, matched in
   memory with the near characters' ids), the search for the spoken line's place and length (no character
   kept; lengths only for a place with more than one; text as long as the character's name passed over), the
   characters manager's 32 words after the set of players (what each leads to, and 0x10FC8 and 0x10FE0 by
   value), `talking_to_first` as a thirteenth pattern, a pattern on a second group of targets. Built and
   verified 2026-12-05. Engine read the README and the code and asked three changes, made at c6fca49: no search
   before the name is counted (`line_searches_held`), no length from a run the copy's end cuts, one sentence of
   the README. The two differences from the owner's yes were told, not asked (Engine's word). With the owner for
   the run.
   **The twenty-sixth round, reviewed** (2026-12-05; the record's "The twenty-sixth round in game"): the camera
   read through the layout held every statement (put to Engine for WHY§614); the ride state reads nothing or
   one; the open kinds' 0x20 stands while an NPC's line is spoken, and the menus' 0x90 is a lead for who is
   spoken to; the set of players behind 0x10EF8 holds neither a spirit nor an invader, nor does the near list.
   Leads for the spirit at 0x10FC8 and 0x10FE0 of the characters manager, not told apart from the place. Owed
   for the next round: a copy without the spirit and without the invader at their own spots; the sets' other
   pointers; whole fits kept first when a list is cut; the near types by value again; the spoken line's place
   and length; the bits table tied to its field (`bits = "open_kinds"`, Engine's four loader checks).
   **The twenty-sixth round** (package 0.1.0-lodestar.36, plan 8, engine bf99dd3 on Engine's 6f2c947; the
   record's "What was changed for the twenty-sixth round"; O195): the camera through the layout, the characters
   manager's whole object in eight phases against a spirit (without, with, without at one grace) and an NPC
   invader, the set of players once a second, the ride state's values, two talks with an NPC for the `talking`
   pattern; the layout's table of the open kinds' bits. Built and verified 2026-12-04/05; README read by Engine
   on 2026-12-05; with the owner for the run. The subtitle's place and length wait for the twenty-seventh round.
   **The twenty-fifth round, reviewed** (2026-12-04; the record's "The twenty-fifth round in game"): confirmed
   (WHY§614): `menus.open_kinds`, `player_character.ride_state` (42 fields). Leads: the camera's transform
   (`camera.view` 0x8, `view.matrix` 0x10 by rows, `view.fov` 0x50): WHY§812's first reading held every
   statement. Not found: a spirit's and an invader's type (none among the 48 nearest read another type), and
   where the summoned are listed (the search read 4 KiB of a manager whose fields lie beyond 0x10000).
   `feat/lodestar` stands on Engine's head 8bd0948 since the merge of 2026-12-04. Owed for the next round: the
   camera through the layout; the ride state's values, for its table; the set of players and the summoned set
   by a scan of the characters manager's whole object against a spirit and an invader at one place; the native
   talk's signals (Engine, WHY§846 on); a names table for the open kinds' bits.
   **The twenty-fifth round** (package 0.1.0-lodestar.35, plan 7, engine 5caeff6; the record's "What was changed
   for the twenty-fifth round"; O182 and the owner's second yes on the list search): the open kinds and the ride
   state through the layout, the camera's matrix searched for and tested against WHY§812, a spirit's and an NPC
   invader's type and where the summoned are listed; built and verified, with Engine for its read and then with
   the owner. To review when the files come: `open_kinds` and `ride_state` by WHY§614 (and the Equipment page's
   bit, and what the number reads at the title); the camera's candidates: which of the four readings holds every
   statement, and the still fractions' places; the types' values by span, and the handle search's places (the
   near list's own entries are not the list sought); the scan's `summoned` and `invaded` fits.
   **The twenty-fourth round, reviewed** (2026-12-04; the record's "The twenty-fourth round in game"): confirmed
   (WHY§614): `loading.load_counter`, `vitals.max_fp`, `vitals.max_stamina` (40 fields). The menus' number at
   0x1C is a set of bits by kind of menu (main, map, grace, system page, a prompt, a fade): "a game menu is open"
   is that number not nothing; it wants a catalogue label of Engine's. `ride_state`'s lead moved from 0x790
   (wrong: the seat and the fight set it too) to 0x7C8. The stamina's dips last under a second: one look a
   second misses most. 0x53B's bit seen again at the death. The statics' pass is cut at eleven seconds in every
   phase. Asked of the owner: what the screen showed in "Sit at the grace", and whether the horse was called in
   the fight. Owed for the next round (Engine's list): the ride state through the layout; the chr_type of an NPC
   invader and of a spirit summon, and the summoned set; the Tarnished crouching and an invisibility effect; the
   camera's matrix (WHY§812).
   **The twenty-fourth round** (package 0.1.0-lodestar.34, plan 6, engine 782c750; the record's "What was changed
   for the twenty-fourth round"; O168): three menus, two mounts, a travel and back, a fight that spends the focus
   and the stamina, two levels, one death; a watch of listed fields with the menu's values and each change's
   time; built and verified, with Engine for its read and then with the owner for their run. To review when the
   files come: the menus' three fields by their values (whether one tells any menu; which catalogue field they
   are, with Engine); the load counter and the ride state by WHY§614; a candidate the seat shares with riding
   (say so, pick none); the two "most" by WHY§745 and §761; the focus and the stamina below their most in the
   fight; 0x53B's bit against the health at nothing; the change times for Grace; and the scan's `phase_late` and
   `phase_overtaken` first: a phase with either was copied less than whole.
   **The twenty-third round, reviewed** (2026-11-29; the record's "The twenty-third round in game"): confirmed
   (WHY§614): `player_data.level` (WHY§708's run) and `player_character.locked_on` (37 fields). Leads: the count
   of loading screens (`loading` 0x44 and 0xD0, the only fits in 215 objects); a game menu open (`menus` 0x1C
   best of fifteen); mounted (90 fields, flags at 0x790 and 0x7C8 of the player's object); the sheet's eight
   attributes at 0x3C to 0x58 and the runes at 0x6C. Not settled: the place by the scan (581 fields; the
   player's block already tells a change), the focus's and the stamina's most (neither moved), the focus and
   the stamina in a fight (neither changed in the run), 0x53B's bit (not seen). Owed to Engine's word:
   `read_player` taking all ones as "no lock". Next round's shape is to be put to the owner.
   **The twenty-third round** (package 0.1.0-lodestar.32, plan 5, engine 8af7021; the record's "What was changed for
   the twenty-third round"; O157, and the owner's yes of 2026-11-29 to its two changes of reading): each state
   twice, four travels between two graces, a level gained, a fight locked on, one death; built and verified, with
   Engine for its read and then with the owner for their run. To review when the files come: the level by
   WHY§708 with the owner's numbers from the chat (never written down), a "most" by WHY§745, the lock's handle
   by the reader's counts, the scan's fits for the menu, the mount, the loading screens and the place, and the
   focus and the stamina in the fight against the quiet spans.
   **The twenty-second round, reviewed** (2026-11-29; the record's "The twenty-second round in game"): confirmed
   (WHY§614): `world_clock.hour`, `save_data.death_count`, `vitals.fp`, `vitals.stamina` (35 fields); for a
   ruling: `max_fp`, `max_stamina`. Enemies keep a stamina where the player does; none near had a focus. The four
   keys did nothing, on foot or in the menu (the owner's word). The scan by phases was starved by the survey and
   the sheet scan before it in the chain (one pass a phase, none with the menu open): mended, it goes before
   them. It gave candidates for the lock (eight fields, the eight bytes at 0x6B0 of the player's object among
   them, to be held against the near characters' handles) and none yet for the menu, the mount, the loading
   screens or the place (6,899 fits in 91 objects: 8 KiB reaches into the neighbours, and one copy a moment
   tells nothing apart). The sprints' verdict asked for too much: away from a fight no stamina is spent. Next:
   those four again with several copies a phase, each state twice, the place by two visits in the objects' own
   sizes; and the level by a level gained (ask the owner).
   **The twenty-second round** (package 0.1.0-lodestar.31, engine dca1f5e; the scan's fits are 4,096 a pattern and
   one number each since the owner's "make sure the limit is high enough to capture everything we need"; the
   record's "What was changed for the twenty-second round"; O151; built, verified and read by Engine, with the owner for their run; a read round
   starts no store since Engine's ruling of 2026-11-28, and a package built on Engine's head is to be looked at
   for what else of the engine's starts in it): plan 4 (`--read-plan 4`, the
   tour), twenty-one tasks and twelve marks. The reader on the focus, the stamina and the count of deaths; the
   sheet scan's "every change a rise by one"; the survey's count of the near characters' focus and stamina; the
   new scan by phases (`PhaseScan`) for the menu's state, the mount, the lock, the count of loading screens and
   the place's id (where a field or a bit fits the tester's phases, never a value); the engine's and GraceUI's
   ride-alongs (EldenNet's own megabytes and reader time; the window's two flags); the four keys T, Tab, V, B
   as a step and the owner's word. A state's verdict is given at the next mark and stays. Engine's rulings on
   the twenty-first (WHY§708): `save_data.player_data` confirmed (31 fields); the hour waits for the watch
   beside the reader across an hour's end; the level for a run with one level gained (to ask the owner for a
   later round); the name's length for its rule. The shared environment needed www.sqlite.org for Engine's head.
   **The twenty-first round, reviewed** (2026-11-28; the record's "The twenty-first round in game"): the report
   whole, the four tasks gathered, the stay's verdict nineteen seconds late (the flags' tree's walk took every
   step the scans yielded until the 333rd second, so the watch read for the last minute only; mended: the walk
   yields too). Confirmed (WHY§614): `world_clock.minute`, `save_data.play_time` (30 fields now). Leads entered:
   `vitals.fp` 0x148, `max_fp` 0x14C, `stamina` 0x154, `max_stamina` 0x158 (the part against the sheet, 104
   passes); `save_data.death_count` 0x94 (hidden as text by the scan; one rise seen by the watch; the tester
   died more than once, so "rose once" could not name it). Still leads: the clock's hour (no second reading in
   the run), 0x53B bit 4 for the player's death (one sighting). For Engine's ruling: `save_data.player_data`
   and `player_data.level` as confirmed. O124: a character of the world has an object of another class at
   0x580. Next round wants: the reader on the four vitals and on the count of deaths, a rule "every change a
   rise by one", a fake-game case whose tree's walk outlasts the round, and Engine's and Grace's ride-alongs
   (asked of the owner first).
   **The twenty-first round** (package 0.1.0-lodestar.28, engine 0ce2889; the record's "What was changed for the
   twenty-first round"; built and verified, waiting for Engine's read and then the owner's run): plan 3
   (`--read-plan 3`, the stay): load somewhere quiet, stand 20 s, the tester's own death, 240 s of free play
   with sprints and a spell or a skill. The owner's wish of 2026-11-27 for a character's focus and stamina is
   O136 (DATA §2.5 D-17); the tasks are O137 and the new reading O138. What it is after: the clock's and the play
   time's second reading (the twentieth round's watch was starved by the scans with a step to themselves, not
   by a short session: WHY§669; they now leave every other step, and the watch has ways to `world_clock` and
   `save_data`); the count of deaths as a field that rose by one once; the player's death by its health, with
   three bits checked at a health of nothing; the sheet's level and name through `world_alone` (never written);
   the focus and the stamina, by holding the main player's part of health against six numbers of the sheet;
   O124's count of characters by their sheet. The stay's verdict rests on the report as written. On the way:
   the watch's hours must step with their minutes (a Debug-only tie in the fake game's clock), and the
   `read-state` case has margins of two seconds (Engine's two failing cases). The owner's document has a Track C
   ("version 1.0 and after") from Engine's survey of 2026-11-27, kept in `later.py` beside its generator; honour
   the survey's "not yet sayable" list when refreshing it.
   **The twentieth round's third run, reviewed** (package 0.1.0-lodestar.27; the record's "The twentieth round's
   third run"; engine fe04479): the report whole (618 KB), all five tasks gathered. The sheet named from the
   owner's status screen (in chat only): level 0x68, the attributes from 0x3C (bare) and 0x288 (as shown),
   health 0x10/0x14, focus 0x1C, stamina 0x2C, the name a run of text at 0x9C (never read); the sheet is
   save_data+0x8 and player+0x580. Leads in the layout: save_data.player_data, player_data.level and name.
   Confirmed by WHY§614: pos and its part, chr_type, block_id (28 fields now). The dead bit does NOT mark the
   main player's death (health at nothing for 11 s, the bit clear); 0x53B bit 4 is a lead for it. The count of
   deaths not found (most likely dropped by the text rule beside a larger number): next round tells, for every
   field, only whether it rose by one once. The owner asked for a progress document (Skyrim's stack against
   Elden Ring's, and what EldenNet needs), which I keep as an artifact of theirs.
   **The twentieth round, run twice and its report lost; rebuilt** (package 0.1.0-lodestar.27, engine 033adec;
   the record's "The twentieth round in game: the report lost to its limit, and what survived"): the sheet
   scan's numbers (some 1,500 an object) took the report past 256 KiB at the first pass, nothing was written
   after the first mark, and the panel said "usable" all the same (mine: no case at the game's sizes, and the
   verdicts came from what was read, not written). Survived: the main player's block changes as it moves; type,
   clock and play time through the reader; "none" (all ones) at 0x38 for a character with no block. Mended: the
   read round's report may be 1 MiB (the owner's word; a kind's own limit, schema 21), up to 2,048 numbers an
   object, the sheet's list halved as a last resort, a report that cannot be written said on the panel (the
   word's highest bit), the fake game's --wide-sheet. Waiting for Engine's read, then the owner's third run and
   their screens.
   **The twentieth round** (package 0.1.0-lodestar.26, engine 5ffdf5a, after Engine's review of .25 widened the scan's text test to every script; the record's "What was changed for the
   twentieth round"; built, verified, waiting for Engine's read and then the owner's run): plan 2 (`--read-plan
   2`): load somewhere quiet, stand 20 s, ride or run one way 60 s, the tester's own death, stand 20 s. The
   sheet scan (O121, O122: numbers written, the report between the owner and me only; text never told) for the
   count of deaths and the level; the reader on the type, the block (its change at a crossing), the main
   player's dead bit against its health at nothing, the clock and the play time; the survey with 21 checks and
   the parts watch (to the ride's end) beside it; and the round tells the launcher's panel what each task
   gathered (watch block version 3, the owner's wish). After the run the owner sends the status screen and other
   pages in chat, to name the numbers. Engine's rule for a confirmed field is WHY§614; 24 fields are confirmed
   in the layout (a field may state its own status).
   **The nineteenth round, run and reviewed** (package 0.1.0-lodestar.24, engine 20825c7; the record's "The
   nineteenth round in game"): EldenNet's own reader read the near characters' seven fields through the layout
   (2,784 characters over 58 frames: every handle its own, the kind and its model, the entity's id in three of
   four, 9 teams, the dead 2 then 4, the on-screen by the phases) and the survey of the same run counts the
   same. The checks told chr_type 0x68 (nothing for the player, the design's 5 for the others) and block_id 0x38
   (where a character is now; 0x70 is the handle's upper half, the map it belongs to); both in the layout as
   leads (engine cef6833). The dead bit stays bit 0 of 0x1C6 (bit 1 never differs; 0x53B bit 4 does). The owner
   ran it three times; the first two failed because they were attacked too early or killed while standing or
   turning the camera (their words): keep such tasks shorter or further off, and say in the steps that such a
   run still counts. Open: the player's block at a crossing, 0x38 for a character with no entity's id, the
   player's own death and its dead bit, last_hit_by. **Next** (to propose to Engine, then ask the owner
   outright): the save data's deaths and the sheet's level and name (the owner's status screen of 2026-11-24, in
   chat only, is there to check against), with the open points above as tasks of the same round; then
   field_area, the menus' screen, the session.
   **The eighteenth round as first sent** (package 0.1.0-lodestar.22, engine 02b0f27, after Engine's read; the record's "What was changed
   for the eighteenth round"): the character survey under plan 1 (`--read-plan 1`; the watch block's `probe_plan`,
   version 2), the owner's O117 and O118. When its files come back: `survey.survey_fields` for the type (small,
   the player's alone), the team, the kind's number (`id_like`, groups), the block (`block_like`); `handles`;
   `pairs` (a kind and its model); `dead_bits` (the fewest against first); `screen_bits`. Then the fields enter
   the layout as leads and the next round reads them through the reader, on the near list's characters too
   (Engine's word).
   **Then (WHY§460's order, and what a ready start still lacks)**: the rest of the character's fields the world's
   and the player's groups need (handle, the ids, team, the dead and on-screen bits, the block), the save data's
   deaths and the sheet's level and name, the place (field_area), the menus' screen and the session. The
   executable chooses what each round checks; the reader then reads it, as in this round. Engine is changing
   `read_world()` to walk the first 48 of a longer near list.
   **What the plan for it was:** A backend entry that reads the world's
   group alone (as `flags_alone` does the flags; `ErBackend` is Engine's to hear of first), so that a round reads
   through the layout: the game's state's slot, the main player, its parts, health and position, and the near
   list, and reports numbers the owner can check on screen (health and its maximum; the slot) and whether the
   position moves with the walk. With it: the near entry's fraction counted over the elements, not required in
   all; the character search's look shortened (71 s in the sixteenth round). Then WHY§460's next subjects.
   Read the other sessions' messages before a package goes out (a correction of Engine's lay unread once).
   **Leads from the owner's executable (the record's "The offline study of the owner's executable")**: the game's
   state's static is 0x3D709A8 (its class's table of methods 0x2A84210; made with the event flags' store, so not
   there at the title), the save's slot the 32-bit number 0xAC0 into its object (compared with -1 and with the
   count of slots in the code); the main player's word 0x1E508 is read by 412 instructions. All leads until the
   fifteenth round shows them. Engine's word (2026-11-23): the executable chooses what each round checks, in
   WHY§460's order; the game's state's class name is not taken from the executable into `leads.toml` (O111:
   nothing of the executable is written down): a round is given the static as a number and reads the object's
   class from the game's own type information in game, as the naming passes do, and the name enters `leads.toml`
   from there (a small change to the round, Lodestar's, for the round after the fifteenth). The package
   0.1.0-lodestar.19 went to the owner after Engine's read. The executable is in the scratch folder `exe/` (never run; to be deleted when the
   work with it is done); the study's scripts are in the scratch folder `review/` (`exe_*.py`, `pe.py`).
   **Research inputs (O111, 2026-11-23)**: the owner's words, "nothing is off limit for our research, the only
   limit is what we ship with the mod publicly, and what we upload to repo." HANDOVER §3 now reads with O111: nothing
   of the game in files, reports or messages, but a file of the owner's own game given to a session to study is
   allowed. Its conditions: each upload in its own folder outside every checkout, read with `python3 -I` from
   scripts kept elsewhere, never run or built, deleted when the work with it is done; nothing of it in a
   repository, package, published page, report or message (numbers and our own labels only); every fact from it a
   lead until the game confirms it (O48); game files from the owner alone; anything personal in it never written
   down, whatever the owner allows in a chat. The one file worth having is the game's executable (asked of the
   owner): with it, the places the code reads through a manager can be listed offline as leads for the rounds.
   **Far fields (Engine's ruling, WHY§506, 2026-11-23; Lodestar's to build, both sides)**: a field of the layout
   may say `far = true`; its `off` may then lie past `copy_size`, up to 0x100000 into its object, and it is read at
   the object's address plus `off` by a copy of its own size (at most 32 bytes: the whole numbers, f32, bool8, bit,
   bits, ptr, handle, vec3f, dlvector; never utf16[n], mat4f or array). A class whose fields are all far may have
   `copy_size = 0`. Each far read counts against the tick's reads. Done on `feat/lodestar` at 5024ee9: the
   schema and its checks in en-gal's layout.cpp (`FieldLayout::far`, `far_at`, `at()`; `ClassLayout::far_bytes`,
   `buffer_size()`), `ErBackend::object` reading each far field by its own copy into the object's buffer past the
   class's copy, tests on a test world whose roster is 0x12000 bytes with its fields 0x10000 in; and the
   characters manager's places in the build's layout as leads (`main_player` 0x1E508, `by_distance` 0x1F1E8,
   `player_set` 0x10EF8, all far; `near_entry` with `chr` at 0 and `distance` at 8, stride 0x10). ARCH §6.3's dated
   note is Engine's.
   The start's use of the layout is Engine's (discovery through the table and the reader at the start, spikes S0-A
   and S0-B, roadmap S10.1.b), shared as Engine says.
   **The layout for a ready start (roadmap S10.1.m, Lodestar's; Engine's order, WHY§460; the list is WHY§459):**
   `game_state` first, in a round of its own; then the pointers and lists by search and class (`main_player`, the
   player set, the near list, parts, vitals, motion, `player_data`); then the moving numbers by invariant with panel
   tasks (hp, pos, death_count, runes, `menus.screen_state`, the HUD's two, dead, on_screen; a task that costs the
   owner something is optional and says its cost); then the constants as leads from our notes. A start may run with
   the structural groups whole and the optional ones off. The two small ones are done (engine a5efb98): a field
   type for a run of bits in a word (the clock), and the play time as a field of `save_data`.
   - **The plan for `game_state`** (the twelfth round, built as planned): our notes' lead is that its `save_slot` is -1 at
     the title and the slot's number once a save is loaded. So: over the data's slots that point at live memory
     (as the play time's search took them), the first 8 KiB of each object, four passes told by the panel's tasks:
     at the title, in the world, at the title again (the owner quits to the title, not out of the game), in the
     world again. A 32-bit field that reads -1, a small number, -1 and the same small number is the candidate; the
     slot's references in the code are its witnesses; one such slot enters the draft table by the invariant recipe.

2. **R1's clean-up (O106)**: done on `feat/lodestar` (3e11238, and its leftovers as WHY§372 ruled in 532e751), commits of their own (the DLL's R1 mode, the
   launcher's `--probe`, R1's package and cases, and what only R1 used in en-gal), and the dated notes are in ARCH
   and DESIGN. What it left in place because something else may use it is listed in the message to Engine that goes
   with the commit.
3. The design document. Grace's answer on the render feed stands (WHY§309): labels step at the reader's rate, and
   smoothing every frame would need GraceUI's `on_present` callback, by a GraceUI proposal.

## What a sitting needs to know

- The container: `feat/engine` is a worktree at `../eldennet-engine`, on `feat/lodestar`; Wine's loader is
  `/usr/lib/wine/wine64` (not on the path); unset `TMPDIR` for it and give each run its own prefix.
- One build tree beside `build` (GCC, Release) at a time; a second tree building only `en_gal_tests` takes a few
  minutes (Clang, clang-cl, MinGW), then it is removed. The full clang-cl build with the fake game's harness
  (`ctest -R fakegame`) takes about 40 minutes and is worth it whenever `boot.cpp`, the test DLL or the harness change.
- Counts to compare against (engine 532e751, after R1's leftovers went): `en_gal_tests` 220 cases on GCC, Clang
  and MinGW, 235 on clang-cl; ctest 29 of 29 on GCC; the harness 109 of 109 without GraceUI's parts.
- The fake game has two accessors of other shapes (never called) and, with `--field-mirror`, a second word that
  holds one manager's address: the read cases name two managers through variants and one behind two slots.
- A class that holds a `GuardedReader` belongs to the part of en-gal that is built both with and without the probe
  option (`EN_GAL_GAME_SOURCES`), never to the offline part: the reader's shape differs between the two, and the
  tests are built with the option on.
- eldennet.dll may import only what `src/eldennet/tests/imports.allow` lists, and every thread entry in it starts
  with `ffi_guard`; `eldennet_dll_checks` (in the clang-cl tree's ctest) says so.
- The owner's reports are uploads: each goes in a folder of its own and is read with `python3 -I` from a script kept
  elsewhere. They hold numbers only, and are not committed; the record in `docs/ops/probes/` holds their counts.
- A string escape in a `gal/` file must be written as a backslash and `u00A7` in the file itself: a shell heredoc
  here turned it into the character, which `lint --gal` refuses.
- Nothing of the game was needed, read or written so far, and no report of the owner's was asked for.
- **The wiki, before a job is written** (the owner, 2026-12-24: "maybe you should use" the Elden Ring wiki at
  eldenring.wiki.fextralife.com "from now on to double check your information"). Whatever a job file or a README says
  of a quest's step, a place, a person or an item is looked up there first: `curl --http1.1`, since the site breaks an
  HTTP/2 request off. What it says is a lead until the game confirms it (O48), and nothing is copied from it. It was
  the owner who saw that package 57's second job had left out the first of the doll's graces.
