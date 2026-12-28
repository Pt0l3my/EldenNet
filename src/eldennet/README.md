# eldennet: the DLL in the game

`eldennet.dll` is EldenNet's engine in the game process (ARCH §2.2, §3), C++20, MIT: the launcher loads it (part 7),
or a player's own loader does. This is the first in-game build's DLL (part 6), reading the game through en-gal and
stepping en-core's v0.1 slice, with GraceUI's connect since part 12 (en-overlay): the banner and the pause badge as
GraceUI notices, EldenNet as a world-state provider, the development Mark on GraceUI's hotkey, and the F11 debug view. No code comes from any other project; it uses nothing of me3 or fromsoftware-rs (O47, O48), and
nothing in it knows the game: every fact comes from `gal/` beside it.

It is built in two parts:

- `en_shell`, portable and tested in every build (`en_shell_tests`): `settings.hpp` (settings.toml as v0.1 reads it),
  `logline.hpp` (the scrubbed log's lines), `rings.hpp` (the channels C1 to C5 and the log's ring), `record.hpp` (the
  recorder's numbers-only lines) and `names.hpp` (the safety checks' file names). en-tools links it for `lint`'s
  recording vocabulary. The read-only round's report, which the probe build fills, is en-gal's
  (`en/gal/lodestar.hpp`), so that the launcher lints it without en-core (ARCH §2.3).
- `eldennet.dll` (`win/`), the clang-cl build's alone (NativeSys needs structured exception handling), and, with the
  tests or the CMake option `EN_PROBE` on, the same DLL with the probe option, `probe/eldennet.dll`, which runs the
  read-only round.
  A release build is `eldennet.dll` alone, and CI's `options` stage refuses `EN_PROBE` there (ARCH §12.1).

## The start (ARCH §1.4, §3.2), as built

`DllMain` does one thing (ARCH §3.1): for `DLL_PROCESS_ATTACH`, en-gal's `sys::boot::on_attach` calls
`DisableThreadLibraryCalls` and starts T1; any other reason returns `TRUE` and nothing else (R14: there is no detach
branch). No static object of the DLL or the modules it links has a dynamic initialiser or an exit-time destructor
(`en_dll_module`, ARCH §3.1, §1.7). Its exports are `DllMain` and `eldennet_instance_marker` (R16).

T1 then runs, each state logged and written to the watch block for the launcher's dev console:

1. **Pin** the module (`GET_MODULE_HANDLE_EX_FLAG_PIN`), and take **R16's mutex** `Local\EldenNet.Instance.<pid>`. A
   second copy finds it, writes one `OutputDebugStringW` line and ends T1: no log, no block, no thread, no task. (ARCH
   §3.2 takes the mutex in Safety; it is taken at Pin here, so that a second copy loaded a moment later cannot overtake
   the first while it gates.)
2. **Gate**: the main module's mapped headers against `gal\builds.toml` beside the DLL (en-gal's `gate_image`).
3. **Safety**: the anti-cheat check (ARCH §5.3: a module whose file name starts with `EasyAntiCheat`, or a parent
   `start_protected_game.exe`); the log starts (`%APPDATA%\EldenNet\logs\eldennet.log`); the launcher's watch block is
   opened, or, under another loader, the watcher is started (`eldennet-launcher.exe --watch <pid>` beside the DLL,
   O71) and its block awaited for 3 s.
4. **Settings**: `%APPDATA%\EldenNet\config\settings.toml` (below); `enabled = false` ends T1 (Off).
5. T6 (the core), T10 (the watcher) and T11 (the log writer) start.
6. An unknown build or anti-cheat takes the **banner path**: WaitWindow, the crash filter, **ConnectB** (below; with
   anti-cheat GraceUI's own check puts it in the notice-only mode), the banner (L1), end.
7. **WaitWindow**: a visible top-level window of the process, polled every 100 ms, at most 120 s from T1's start.
8. **Connect** (`overlay.cpp`, en-overlay): GraceUI found by graceui-sys's look (its module name, an export scan, then
   `GraceUI\graceui.dll` in the game's folder, which it loads), again every 250 ms for at most 30 s, but at once when no
   copy is installed there and none is loaded (graceui-sys's own rule, `GRACEUI_SYS_STOP_IF_ABSENT`, GraceUI D164); then
   `connect` as `eldennet`, with its floor (GraceUI 0.2.171) and the caps it uses, and, connected, the F11 view, the
   Mark's hotkey and, on the main path, the conversation's surfaces with GraceUI's own fonts read from its folder
   (below; `surfaces state=… faces=… talk=… chord=… wake=…`). One log line, `connect ok=… outcome=… how=… looks=… installed=… graceui=… view=… mark=…
   mark_bound=… world=…` (`view=unbound` when F11 was taken first, with a line `view hotkey=unbound` beside it); a
   failed connect (absent, too old, a duplicate id, inactive, refused) leaves EldenNet headless, nothing drawn (ARCH
   §10.3), and the start goes on. `overlay.connect = false` skips it (`connect skipped=1 why=off`).
9. **Discover**: the layout, `recipes.toml`, `ids.toml` and `patterns.toml` where the folder holds them (en-gal's
   `discover_with_retries`: at once, then +5, +15, +30 s), for a reader on a thread of our own
   (`FrameProvider::OwnThread`; proposal 0005 §9.4, O101). What the build's table holds (the layout's `[item.*]`
   entries, Lodestar) is taken from it and checked, and nothing looks for it; what it does not hold yet is found as
   before. No registration function, task hub or `[task]` is asked for, and the game's getter is never called: the
   line `discovery … table=… table_refused=… getter_calls=0 …`.
10. **WaitEngine**: a static the game sets as it starts is non-null (the task hub's instance where discovery has it,
    else the module handle's; `engine ready=1 by=<label>`), at most 120 s from T1's start. Then the **crash filter**
    is installed: after the game's C runtime has installed its own, which replaced an earlier one (WHY§172).
11. **Reader**: T2, a thread of EldenNet's own, is made suspended; the stack table is made again with T2's stack in it
    and without T1's (WHY§190); then T2 is let go: `reader started=1 stacks=… period_ms=100`. Nothing of the game is
    called and nothing is registered with it (O101 (b)). In a run of GraceUI's observer (the launcher's `--spike s0e`
    or `s4`, S0-E's present-hook half and S4, read from the watch block; en-proto's `observer_run`), T1 stops at the
    start of Reader instead, before the reader is made: `reader skipped=1 why=spike spike=<word>`, then the
    `spike_run` banner (GraceUI's notice when connected) and L1. What a stopped start keeps runs on: T6 (the core,
    the status block, the status lines), T10, T11, the connect and F11's view (`debug.panel`), the recorder (its
    header carries the word). Nothing waits for the task, which T6 and the view read only once it is set, and the
    crash filter stays in. (`s0e_alone` loads no eldennet.dll at all.) If such a run stops sooner, at a stop of the
    reading's own (an unknown build, discovery, the register, inert: the owner's package carries no reader data for
    the real game), the log line and the init keep that reason while the banner shown is `spike_run`, the test run's
    plain note ("EldenNet test run: it makes no call into the game", normal tone, not a warning); anti-cheat, the
    session and a game that did not start show their own (boot.cpp's `show_banner`).
12. **FirstReading**: at most 30 s for the reader to pass phase A and build its first snapshot
    (`first_reading state=running ms=…`); else Inert and its banner (`no_reading`, or the task's own reason).
13. **Ready**: DataReady went to the core on C2; another module exporting `eldennet_instance_marker` is logged as a
    second copy that idles (the toast comes with GraceUI, ARCH §1.6). T1 ends.

### With no game (O76; proposal 0014 §4)

The dashboard's program loads the same DLL to show EldenNet's pages in the browser while the game is closed. It exports
one struct, `eldennet_off_game` (en-proto's `offgame.hpp`), which T1 looks for in the process's own executable right
after Pin; the game's executable exports no such name, so nothing else can take this path. Then:

1. **Safety**: the anti-cheat check as above. The log is a file of its own, `logs\dashboard.log`, so that the last
   session's stays as the game left it. No watch block, no crash filter, no watcher program.
2. **Settings**, as above; `enabled = false` does not end it, since turning EldenNet on again is what the player may
   have come for.
3. T6, T10 and T11 start, then T7 to T9 as in the game. The core's first input is `CoreInput::OffGame`: it asks no
   model for anything, says nothing and writes nothing. The store lists the account's saved characters (`saved
   characters=… ready=…`) and the one played last is opened for reading alone (`browse slot=…`, `store_open`).
4. **Connect** to the GraceUI the program loaded: the browser's view alone, with no F11 view, no Mark and none of the
   conversation's surfaces (`connect … path=off_game`), whatever `overlay.connect` says.

The struct holds the answer for the program: `Open`, or `Failed` with the reason (another release's program, anti-cheat,
no data folder, no GraceUI). When the program sets `stop`, the file read is closed, and once T11 has written every
setting, or two seconds later, the answer is `Stopped` and the program may end the process.

The watch block's states for this start, `reader` and `first_reading`, were appended to en-proto's list; `register`
and `first_tick` keep their numbers there for the game's task, which nothing enters now (R1, retired 2026-11-22,
O106).

**An S0 run** (the launcher's `--spike s0a`, `s0b`, `s0c`, `s0d` or `s0d-crash`; DESIGN §16.1 on the table-based start,
roadmap S10.1.b; `spike.cpp`, en_shell's `spikerun.hpp`) is this start, run as far as gal/'s layout allows, with a
report beside it: at Safety the run's folder (`ELDENNET_SPIKE_DIR`, accepted only as the launcher's
`<data>\spikes\<word>-<n>`), after Discover its counts and the build's table as checked, before Reader (S0-D, a probe
build) the trial, 20 guarded copies forced to fault by each copy primitive (the SEH copy at a page of our own with no
access, ReadProcessMemory at the null page), and the group the reader's faults go into (settings.toml's probe table
where it names one, else the first optional group this start reads, every read of it from 2 s into the world); at the
terminal state, before T1 says so, the table checked again over the image as it is then (`spike_stopped … rechecked=…
changed=…`) and `eldennet-spike.json` written, which T6 writes again every 10 s with the reader's counts (snapshots,
torn, held, unconfirmed, the faults by kind, the groups tripped, the p99). A start that stops short of its reading
says why (`waits`: layout, files, build, anticheat, not_started). The S0 sessions (`s0b`, `s0c`, `s0d`) record
whatever settings.toml says. A discovery refused only for a required static that has no place in the table and no way
to be found, as the real game's `game_state` today (WHY§459), stops at the banner with the detail `layout`, and an S0
run then checks the table with one pass that refuses nothing for such a static (en-gal's `partial`).

A probe build with `probe = { round = "read" }`, or asked by the launcher's `--read`, runs the read-only round after
Connect instead (below), but never in a run of GraceUI's observer: there settings.toml's round is set aside
(`probe round=read skipped=1 why=spike`) and the start stops at Reader, and the launcher refuses `--read` with those
spikes.

## The threads and channels (ARCH §1.2, §1.3)

- **T2, the reader**, a thread of EldenNet's own (O101; never the game's thread), steps en-gal's `ReaderLoop` about
  thirty times a second for as long as the game runs: each step runs the task (en-gal's `GalTask` with
  `own_thread_options()` and steady reading, behind a body that names the thread for the crash filter, whose record
  says `reader` for it and `game` for the thread of the game's window, and in a probe build arms the allocation watch
  and S0-D's fault injection) through `Io`, the task's TaskIo:
  C1 is a `SnapSlot` (two preallocated snapshots; the newest wins and an overwrite marks the next `gap`), C2, C4 and C5
  are SPSC rings of 64. Nothing on it waits or allocates (R6); the probe build counts any allocation there.
- **T6, the core**, waits on one wake signal and, once connected, GraceUI's wait handle (ABI 1.5; or 100 ms), then
  loads the conversation's content once T1 has read it, drains T1's banners, C2's lifecycle messages and C1's newest
  snapshot, in that order, tells the core the model client's health when it changes and hands it the client's events,
  and steps en-core's slice on each and on a 100 ms tick. Once T1 has connected to
  GraceUI, T6 alone calls it, after each wake (`overlay_tick`, below). C14's atomics (anti-cheat,
  `ersc.dll`) join each snapshot's session before the core judges it. It sends the core's commands on C4 (an outbox
  past a full ring), frees retired watch lists (C5), keeps the status block (the core's phase, level and gate flags,
  snapshots, faults, the groups tripped, the task's p99), records the Marks, logs each change and a status line every
  10 s (with `events=`, how many of Augur's events there have been, `ai_paused=`, and `calls=`, the model calls
  recorded), hands each change and each of Augur's events of
  the step to the F11 view's rings, and notes a stall (a running task with no snapshot for 5 s, at which the core shuts
  its gate; WHY§1820). A probe build honours the launcher's crash request (S0-D's `s0d-crash`) on this thread. An
  exception that a part of the core held is one line (`part_fault part=… off=… kind=…`); one that left its step ends it
  for the session (`core_fault where=step kind=…`; ARCH R8): a new core takes its place for the banner alone, the calls
  stop, the game has its input back and the pages say why. What a guard of the DLL's own caught is told once
  (`guard caught=…`), and the thread's end, which has no other cause, too (`core_ended`). Its stack is 8 MB (ARCH §10.2).
- **T10, the watcher** (`watcher.cpp`), repeats the anti-cheat module check and looks for `ersc.dll` (C14), every 5 s
  in the first two minutes, while other mods are still being loaded, then every 60 s. What it has seen once it never
  forgets, and a list of modules Windows would not give counts as no answer: at the start EldenNet then stays off
  (`safety modules=0`), and later the next look asks again. From T1's read on it watches the overrides folder, and all
  below it, by Windows' change signal, and the data folder for one made, renamed or deleted later. Half a second after
  the last change, 5 s after the first at most (`settle.hpp`), it reads the whole folder as T1 did and, where it
  differs, makes the content's parts (en-core's `content_again.hpp`; `content_again files=… refused=… ok=… ms=…`). T6
  takes the newest once no conversation is open and no write of the editor's is on its way (`content_load why=files …
  held=…`), `held` counting the player's own files refused as they stand, whose versions before stay in use (NPC §4.7).
  `config\` it watches the same way: settings.toml and the servers' file, changed by hand, are read again and taken where
  they hold (`settings_again`, `ai_again`).
- **The game's own talk** (O267; `game_lines.cpp`, T6), while `debug.game_talk` is on and the Tarnished in the world:
  eldennet-devkit.exe runs beside the game and reads the talk scripts (en-shell's `talk_scripts.hpp`); the flags a script
  asks about and the words of its rows are read on T2 by two rings of the Shell's (`talk_asks`, `talk_tolds`), never in a
  snapshot, as they stand while the talk is only offered; `talk_read.hpp` has the order of it. The log tells the reader's steps (`game_lines what=reader does=… how=…`),
  what it holds and has cost each minute (`reader_use`), whether the game's words can be read (`words state=…`), what
  each reading came to (`known`, `unknown why=…`, `late`), whether the game then said the lines that were named (`said
  named=… first=… in_order=…`, or why none was, `none=…`: `talk_said.hpp`, the only proof of a reading) and which of
  the game's tables had its words, with the longest met there (`texts of= table= …`), in counts alone; the core's own
  notes are `game_talk`.
- **Own-initiative lines** (v0.4 slice 3): T2's `push_render` publishes each render feed into a triple buffer
  (en_shell's `Latest`, C3), which T6 takes each wake and hands, with whether the newest snapshot's camera group reads,
  to the surfaces (`overlay_show`), which draw the model's barks in the feed and as labels and answer `BarkShown` and
  `BarkDropped` on T6's mono clock, the one the core and the render feed's stamp share. The core is given the game
  build's key (`gal/builds.toml`'s, from the gate) at T6's start (`checks build=…`), which chooses the checks record.
  Each of the scheduler's notes is logged by its words and numbers (`bark_note what=admitted|shown|dropped id= trigger=
  class= seed= why=`), each first frame with what it had (`bark what=shown id= t_ms= label= chevron= render=`), each
  drop with its reason (`bark what=dropped id= reason=late|offscreen`), never a line's text. C4 for the bark slots
  (en_shell's `c4.hpp`): `ai_submit` refuses a `bark_live` or `bark_pool` request while the core's last step was dormant
  or gated (`llm what=submit result=dormant`), and the status line counts the slots' requests sent and refused
  (`bark_sent=`, `bark_refused=`).
- **T11, the log writer**: any thread pushes a fixed line onto a ring of 512 and never waits (a full ring drops and
  counts); T11 writes `[date time] ELDENNET <event> key=value ... t=<ms since T1's start>` to `logs\eldennet.log`,
  rotated past 1 MiB with one older file kept. A line holds numbers and words only (`[A-Za-z0-9_.+-]`, at most 48 characters):
  anything else a caller passes is written as `redacted`, so no path, user name or text can reach the log.
  Beside it T11 writes the model calls' two files (O240; en_shell's `callfiles.hpp`), as SkyrimNet keeps them: every
  request as it went out in `requests.log` and every answer as it came in `replies.log` (`dashboard-…` off game), whole,
  masked as AI › Payloads masks (PV5). Each run begins them anew and keeps the last run's as `….1.log`; one past 32 MiB
  is moved aside likewise; a forget deletes them all; no report, page or stream reads them. A request answering a line
  in which a name was typed askew says how it was read (`names_read`), as its entry on the page does; `eldennet.log`
  never does. A word typed with a slip that was read as another stands on the page alone. T6 posts the entries
  (`ai_pump`), at most 16 MiB waiting, and a write that fails is logged once (`call_files op=write ok=0`).

## GraceUI on T6 (part 12; `overlay.cpp`)

After each wake, once T1 has published the connection:

- **The banner**: en-core's L1 banner, in its text (ARCH §5.4, §10.3, en-core's `banner_text`, with the game build's
  number, read from the image when the gate refused it), as one notice under EldenNet's key 1 with a duration of 0, in
  the warning tone, replaced in place when the reason changes; it works in the anti-cheat's notice-only mode. **The
  pause badge**, "EldenNet paused (multiplayer)", likewise under key 2, withdrawn by an empty text. Each is logged
  (`notice what=banner|badge … status=…`).
- **The world-state claims** (GraceUI D78), sent when they change (`world flags=…`): the title and loading from the
  core's phase, multiplayer from the badge or the gate's session reasons, the anti-cheat from C14, danger from the
  core (`Conversation::danger`); a game menu is a stand-in (en-overlay's `world.hpp`).
- **The Mark** (O90): GraceUI's hotkey `mark` on Pause, registered when the launcher's console holds Pause (or at
  connect with `debug.panel`), then, once it is bound, the watch block's ring asked for (`marks source=asked`, then
  `source=eldennet` once the launcher has let its key go and handed it over; with no console, at once). Each press is
  then a Mark of EldenNet's own, stamped when T6 takes it (at most 100 ms after it), numbered on in the same ring and
  recorded like the launcher's. Without a block, EldenNet keeps a ring of its own. Until the hand-over, a press is
  logged as not taken; the launcher's Pause stays the Mark whenever GraceUI is absent. When
  another mod's hotkey took Pause first, GraceUI registers EldenNet's unbound (`GRACEUI_UNBOUND`, D164): the ring is
  never asked for, and the launcher's Pause stays the Mark (`marks source=launcher bound=0`; registered on T6,
  `mark_hotkey status=11 bound=0`).
- **The F11 view** (`debug.panel = true`; PAGES SP8, off by default): `poll`'s F11 presses open and close it; while it
  is open each wake builds a frame of EldenNet's status on Dear ImGui's core and submits it (`view presses=… open=…
  events=…`, the events it lists). It shows T1's state and discovery's items, en-core's phase, level, banner and gate,
  the task's snapshots, p99 and read mode, each read group's state, the groups tripped, the faults by kind, the Marks,
  GraceUI's version, Augur's last ten events with their audiences (each mapped on T6 to en-augur's words, `words.hpp`:
  no handle, key or name) and en-core's last five changes; no game text (en-overlay's README).
- **EldenNet's pages** (en-overlay's space, PAGES; GraceUI D169): registered by T1 at the connect (`connect … pages=0`
  when GraceUI took it; both views on the main path, the game's alone on the banner path). T6 keeps the space from its
  first wake, its logs stream fed from every line T11 writes (a tail ring of 256, T11 to T6), and, connected, fills its
  facts from the core, the task, the block and the shell, and lets `step` hand it GraceUI's events: each topic watched
  or no longer and each command logged (`page what=watched|unwatched topic=…`, `page what=command name=… key=…
  result=…`), every command answered at once. A change is applied (`setting key=… effect=now|next_launch`: the log's
  detail at once, the developer views and the recording from the next launch) and, after 300 ms with no other (D14),
  every change of the session is handed to T11, which reads settings.toml again, edits it (en_shell's `edit_settings`:
  every other key and table kept, comments not; a file the parse refuses is never written over) and writes it beside
  and renames it over (`settings_write ok=… keys=… why=…`). T6 does no file work for the pages.
- **The AI pages** (`ai.cpp`; PAGES §4.6.2, ARCH §11): T1, on the main path after Safety, reads `providers.toml` and
  `secrets.toml` from the config folder, the presets from a `models.toml` in `content\eldenring\` beside the DLL or,
  without one, those built in (en-llm's `shipped_models()`; `models=` says which, 1 for the file), and makes en-llm's
  WinHTTP transport (the system's `winhttp.dll` by its full path); `ai_files providers=… models=… secrets=…
  transport=…`. T6 parses them with en-llm (`ai_config result=ready|missing|refused …`, a refusal by its file and line
  alone with the refusal's kind, `why=credentials|query|plain_public|plain_cloud|plain_key|scheme|other`, never its
  message; the pages say why in words, by the line), fills the space's `AiFacts` each wake (the files' parts only when they change; the
  configuration's `revision`, which rises with each edit taken; what each provider listed at its newest answered list,
  for the pickers and its row alone, never logged), and takes the space's changes and requests. Each is one edit of
  `providers.toml` (en-llm's `ProvidersEdit`), logged as `ai_change what=…`: where models run (`where`; a job still on
  the side left follows Dialogue, `jobs_kept`, and the picks made on a side come back with it this session,
  `jobs_back`), a service EldenNet knows with its key
  (`add_service`), one of the player's own (`add_own`: OpenAI-compatible, under an id of its own that never comes from
  its address; local when reached by http:// on this PC or the home network, with no key's place, which this PC's may
  get on its row once a call asks for a key and the home network's never; else cloud with its key in `secrets:<id>`),
  a job's pick (`provider|model|job_reset`: a provider is all it needs), the jobs of a server of the player's own that
  refused a title (`named`: by the model it holds loaded, or the first it lists; a try-out that met the refusal runs
  again; a cloud service's refusal is told on the page instead), every job on one (`all_jobs`), Remove (`remove`:
  the jobs it did go to another one where there is one), and a key on a row (`key name=… set=…`: cleaned, the request's
  copy overwritten; a provider with no key's place gets `secrets:<id>` first, `key_place`, but only once a call was
  refused for want of a key; never one whose address is http:// to another computer or whose key is an environment
  variable's). Each is checked by parsing the result first and then posted to T11, which makes the same change on the
  file as it is then (`ai_write file=providers|secrets ok=… why=…`; secrets.toml written with an access list for this
  user alone, `write_private`).
  Nobody has to press anything for the first set-up: a provider is asked for its models when it is added, when its key
  is set and when the pages with the tables open (`models_list result=answered listed=… loaded=… ms=…`, one line a
  provider), and while they are open and the player runs servers of their own with none on this PC yet, this PC is
  searched for one every fifteen seconds (`servers_found result=ok found=… added=… ms=…`; 127.0.0.1 alone, over once
  one was found or removed). While nobody does Dialogue, the first provider that may answer does every job at
  once (`jobs_server`, `jobs_preset`, `jobs_service`), with no model asked for: a server of the player's own before a
  service, which costs money, and one that has listed its models before one that has not. A server that got the jobs so,
  before it had ever answered, gives them up to one that does, should it not answer when it is asked. The lists, the search and Try every job run on en-llm's
  handle (T7–T8), which T6 makes when one first needs it (`ai_service ok=1 workers=…`) and tells the core's gate at
  each wake; its notify sets T6's wake. A try-out's end is one line of words and numbers (`selftest result=passed
  verdict=quick … first_token_ms=… tps=…`). en-llm's own log lines are not taken (a server's message could reach
  them).
- **The first conversation** (`conversation.cpp`, `ai.cpp`, `overlay.cpp`; WHY§364, part C): T1, on the main path,
  reads the overrides folder (`%APPDATA%\EldenNet\overrides\`, DESIGN §11.4: every `.toml`, `.md` and `.j2`, each
  within its cap) and
  the realm, the game's; `ELDENNET_TEST_REALM=eval` in the environment is the tests' switch, which a probe build alone
  takes and the release DLL refuses (`realm asked=eval accepted=0`), so a test persona never resolves in a player's
  game (NPC §2.1). T6 loads them into the core after the shipped content (`content_load ok=… personas=… bound=…
  warnings=… disabled=… checks=…`: the personas the overrides' `disable.toml` turned off, ARCH §11.6, and whether the
  content holds a checks record for the running build, without which every check is unknown); the first error
  or warning is shown once as a GraceUI notice (key 5, 15 s) naming its file, key and line in fixed words, never the
  text (NPC §4.7). Each load, at the start, after a change in the folder and after a write of the profile editor's, is
  recorded for Content packs (en-core's `record_load`, PAGES §4.6.9) in T6's `ContentView`, with the files the read left
  out (a link, a folder nested too deep, past 256 files, or unreadable) by their paths relative to the folder (64
  named at most, the rest counted), which en-overlay's space publishes. Each step's
  requests go to en-llm's handle (made at the first that needs one), its cancels cancel them, and the handle's events
  for the conversation's ids go back to the core; its health (the dialogue slot usable, and the `decisions` slot's model, its own or the one it
  borrows, with its first-token bound) is the core's NetHealth. After
  the step, `poll`'s events of the surfaces (the talk key, Tab, the box's typing) go to the core in the same wake and
  the newest UiModel is drawn (en-overlay's chat.hpp); what that raises (PageShown, Close) goes to the core at once.
  The log holds the conversation by kinds and numbers alone: `chat what=open_key|opened|submit|page_shown|close|skip`
  (`opened`: the talk key's poll and the box's first submit, `ms` between), `commit kind=… conv=… reply=… page=…
  chars=…`, `llm what=submit|cancel … id=…`; never the chat's or the model's text.
- **The profile editor** (`profiles.cpp`, `logger.cpp`, `ai.cpp`; S7.2.b, NPC §4.7): once the content loads, T6 keeps
  the files it was loaded from and the realm, and works out Characters › Named NPCs' rows from the loaded personas (a
  test persona only in the tests' realm), each with the player's own layer file as it stands (read with en-core's
  `read_layer` and checked with `check_layer`: saved, with warnings, refused, a newer file, or the shipped profile
  changed since). The editor's commands, as the space hands them over: a check runs en-core's `check_layer` over the
  kept files with the doc's layer in place and is answered at once; a save on a revision that is not the file's is a
  `conflict`; one the check refuses is `invalid_value` with its messages; otherwise T11 writes it (C17's eight at most
  waiting, else `busy`) beside the file and renames it over it, the previous kept as `<file>.bak`, and the save is
  answered when it is written, naming the same row (D218). A reset moves the file to the `.bak`; a restore reads the
  `.bak`, checks it and writes it at the next revision. After a write the content is loaded again once no
  conversation is open, so the next line takes it. A draft, on the player's click only, one at a time, 20 a session,
  while the gate allows the network and the draft slot (or the dialogue slot it borrows) has a model, goes to en-llm's
  handle on the `draft` slot as the player's own request (ids from `kDraftRequests`); its reply is read by en-core's
  `read_draft` with the pack's lexicon and answered as proposals, and a draft whose page every view has left is
  cancelled. A save that takes a draft's proposal marks the layer `drafted = "assisted"` (PL12). The log holds
  `profile what=check|save|reset|restore|draft target=… rev=… result=…`, `profile_file op=… ok=… bytes=…` and
  `content_load why=profile …`: never the player's text, notes or the draft.
- **The model calls' record and Pause AI** (`ai.cpp`, `conversation.cpp`, `shell.cpp`; PAGES §4.6.1, §4.6.2; D15,
  S11.4.a): T6 keeps en-core's `CallRecord` in the Shell (20 rows, 200 with `debug.panel`) and tells it of every call
  v0.2 makes: the core's requests with their notes and the pages it committed (`record_step`, before the requests go),
  a draft as it is handed over, a request the handle did not take, and each of the handle's events (`ai_pump`), the
  self-test's and the model list's made rows at their first event; and, each wake, the client's count of the hour's
  requests and `budget.requests_per_hour`. `ai_calls` answers it for the space's `calls` and `usage`. Pause AI for this
  session: `ai_pause(on)` (the space's `ai.pause` with `{"on": bool}`) is taken by the core in the same wake, after
  `overlay_tick` (`CoreInput::Pause`: L2, or back), then `ai_pause_taken` keeps the flag for the DLL's own refusals and
  stops a running self-test or model list (`ai_pause on=… changed=… selftest_stopped=… list_stopped=…`); `ai_paused`
  answers it for `status.ai_paused`. While it is on, `ai_submit` refuses and the record keeps no row (`llm what=submit
  result=paused`), the self-test and the model list are refused (`selftest result=refused why=paused`, `models_list
  result=refused why=paused`), and a draft is blocked with en-proto's `kAiPausedDraft`. Never stored: every start has it
  off. The tests' switch, `ELDENNET_TEST_PAUSE=on` in the environment, pauses from T6's start in a probe build alone;
  the release DLL logs `ai_pause asked=test accepted=0` and refuses. The pages bind it (`overlay.cpp`): each wake
  `SpaceFacts::calls` is `ai_calls` and `SpaceFacts::ai_paused` is `ai_paused` (AI › Payloads, Home's line on the calls
  and the Status card's line); the space's `ai.pause`, GraceUI's quick switch, comes as an `AiRequest` of kind Pause,
  which `ai_request` hands to `ai_pause` whether or not the AI files are read (`page what=command name=ai.pause key=on
  result=ok`); and the space refuses `selftest.run` and `models.list` itself while paused, in en-proto's
  `kAiPausedSelfTest` and `kAiPausedModelList`, before the DLL would.
- **System › Traces and Performance** (`shell.cpp`, `overlay.cpp`, `platform.cpp`; PAGES §4.6.7; S11.4.a): each wake
  `SpaceFacts::traces` is `ai_traces` (the record's lines, the first page shown from the commit of each reply's first
  page, which `record_step` now times), and `SpaceFacts::perf` a `PerfView` that `fill_perf` makes: the reader's steps
  and readings from the task's histograms (`step_times`), the core's steps from `Shell::core_us`, C13's histogram that
  T6 fills around each `Core::step` alone, timed by QPC in µs (`mono_us`), and the core's log in memory (its entries,
  those dropped, its capacity), and what each frame with words over heads cost (Floating Text's `on_present`
  callback, by GraceUI's own measure). Nothing of GraceUI's or the game's, and it counts none of its memory. The log
  has the same figures every ten minutes and at each return to the title (`cost`, and `answers` for the first pages).
- **Tools › Workshop** (`workshop.cpp`, `ai.cpp`, `shell.cpp`, `overlay.cpp`; PAGES §4.6.8, SP8; S11.4.a): en_shell's
  `Workshop` (`workshop.hpp`) kept on T6 while the space's own `debug.panel` is on, as it publishes it (the page follows
  the switch at once, F11 waits for the next start: O130 (a)), and emptied at the wake it goes off, one log line each
  way (`workshop on=1|0`). `ai_submit` hands it each chat request before it is sent (the conversation's, a reply or an
  own-initiative line, and the profile editor's drafts; never the self-test's or a model list's), `ai_pump` each of the
  model client's events for them; the step's every one of Augur's events goes to the space's stream through it, in the
  golden form with the session's handle names; each new snapshot's characters that bind no persona are kept with their
  TOML; and while Workshop's world, known or kinds topic is watched, they are built from the core at most once a
  second. Every text is scrubbed first (`ai_redact`: each configured key's value and each secret header's, then
  en-llm's `redact_credentials`; then the playthrough's name, matched whole, en_shell's `mask_name`). `SpaceFacts::
  workshop` is `workshop_tick`'s, null while off. Nothing of it is written, logged or recorded.
- GraceUI gone (`poll` answers not connected or inactive): `overlay lost=1`, and nothing more is called.

## The watch block and the crash filter (O71, O90)

EldenNet's side of en-proto's `watch.hpp`: T1's states and the time to its terminal one, discovery's counts, the
status above, the Marks the launcher stamps, and the launcher's requests. The **crash filter** is chained to the one
it replaces and writes one record per process (a fault inside it, or a second at once, goes straight on): the code,
the thread (game, init or other), whether it chained, and the faulting module's file name and offset (en-gal's
`fault_site`: no folder), then the calls that led there, at most sixteen, each as a module and an offset (en-gal's
`calls_before`, by the programs' own unwind tables, every step guarded; WHY§2020); then it wakes the watcher and waits
for it at most 2 s. It allocates nothing and calls nothing of the C runtime; after a stack overflow it skips the module
look-up and the calls too, so it works in the few KB a thread has left then, and ends the process itself with the overflow's code instead of passing it on (under Wine, passing it
on hung the process for good, with any filter of a DLL's; WHY§196). Every other exception goes on to the filter before
ours.

## Settings (ARCH §11.5, as far as v0.1 goes)

```toml
schema = 2
enabled = true                                  # false: Off, T1 ends at once
features = { chat = true, self_awareness = true }   # and ARCH §11.5's seven others; v0.2 acts on these two
range = { talk_m = 25.0, hear_m = 20.0, fight_m = 40.0 }
debug = { panel = false, record_sessions = false, log_level = "info",   # panel: F11's view; log_level: error .. debug
          game_talk = "off" }                   # the game's own talk in the person's words (O267): "dry" makes and
                                                # counts them for the log alone; "after" and "over" say them too
overlay = { connect = true }                    # GraceUI's connect (part 12); false: headless, Connect skipped
gal = { copy = "seh" }                          # or "rpm": ReadProcessMemory on our own process (S0-D)
probe = { round = "read", settle_s = 10,
          fault_group = "camera", fault_every = 0, fault_after_s = 2,
          quiet_from_s = 0, quiet_s = 0,        # a probe build's only (EN_PROBE); quiet_*: a reader that stops
          throw_in = "none", throw_after_s = 0, throw_times = 1 }   # internal errors in a part of the core
                                                # round = "read": the read-only round (no call; below)
```

Strict: a key no schema defines, a value of the wrong type or out of range refuses the whole file, and the defaults
are used, with each problem's place in the log (never a value). `features` (ARCH §11.5's nine switches) and `range`
(`talk_m` 3 to 30, `hear_m` 8 to 30, `fight_m` 10 to 40, a whole number or not; en-core's `behaviour.hpp`) are read
since the first conversation's polish (WHY§476): T6 hands them to `Core::set_behaviour` as it makes the core (`behaviour
from=settings ok=1`), and a pages' change of one of their keys at the next step, on the behaviour the core holds
(`setting key=… effect=next_step`, then `behaviour from=pages ok=…`), written to settings.toml with the session's other
edits; a value the core would refuse is neither applied nor written (`effect=refused`), and one the core refuses keeps
the old (`ok=0 key=…`): the log names the key, never its value. No page offers these keys yet. ARCH §11.5's tables for
later increments (`autonomy`, `pacing`, `ui`, `pools`, `budget`, `safety`, `hotkeys`, `augur`, `reactions`, `allow`)
are accepted as tables and not read yet. `ELDENNET_APPDATA`, in the environment, stands for `%APPDATA%` (development and the tests,
as the launcher's `--appdata` does).

## A saved bug report

A bug report saved in game (Tools › Bug report) is written by T11 to
`%APPDATA%\EldenNet\reports\eldennet-report-<day>.txt`
(`win/report.cpp`, `logger.cpp`), or under the next free name of the day, never over another.

## The recorder (ARCH §7.5, numbers only)

With `debug.record_sessions = true`, T6 writes `%APPDATA%\EldenNet\recordings\<date>-<time>-<pid>-<n>.ensnap.jsonl`:
plain JSON Lines (no zstd yet: plan §1.3), rotated past 256 MB, flushed every second. Each line is one report of the kind
`recording` through en-gal's closed-vocabulary writer on one line: `{"report":"recording","schema":1,"t":<mono ms>,
"k":"header"|"snap"|"life"|"banner"|"change"|"cmd"|"mark",...}`. `eldennet-engine lint --recording` checks a file, and
DataPiler's guard can check it key by key (O73). `record.hpp`'s `read_recorded_line` reads a line back with the same
words, into what the tools need (eldennet-engine's rec-stats, replay and spike-report): what en-core's slice reads of a
snapshot, the lifecycle messages (a playthrough's name a stand-in of its recorded length), the banners, the changes,
the commands' kinds and the Marks; the rest is counted, not rebuilt. Numbers only by construction: there is no free string, so no name,
SteamID, path, game text or param value can be written. A text look-up's answer keeps its table, id and whether it was
found; a param row its param, id and field count; PlaythroughReady its slot, class, keepsake, play time and the name's
length. Keyed hashes and redacted text wait for S10.2.d.

Tools › Workshop's Record this session (the space's `recording.set` {on}, sensitive) starts a recording now, a new file
of the session's stem with its header first (`recording open=1 file=<n>`, `recording from=workshop`), or flushes and
closes the one being written (`recording open=0 why=stopped file=<n>`), in the same wake, after the overlay's tick; a
press for what is already so changes nothing, and settings.toml is not written. Workshop shows why it is on or off
(`Shell::record`: the setting at the start, an S0 run, started or stopped there, or a file that could not be opened),
the file's number, lines and size; System › Status's Recording check and the bug report follow it.

## The read-only round (Lodestar's step L5; a probe build with `probe = { round = "read" }`)

`probe_read.cpp`. It calls nothing of the game, registers nothing and writes nothing to it; it is the one round a
probe build runs (R1, the round with one call into the game, was retired 2026-11-22, O106).

**How the owner starts it.** `eldennet-launcher --read` writes its request into the watch block's `control.probe`
before it loads anything, and EldenNet answers there at Settings: a probe build accepts (`probe.round` becomes `read`,
with the file's other probe settings); a release build, or EldenNet turned off, refuses and stops at once (T1 ends in
Exit: no other start). The log's `probe asked=read accepted=…` line says which. settings.toml's `probe` table still
works alone (the tests). `round = "r1"` and R1's own keys (`register`, `object_size`) are refused like any unknown
word or key.

On T1, after Connect and `settle_s` seconds:

1. **The finder over the live image** (en-gal's `lodestar::find`, with gal/'s `leads.toml`, `recipes.toml`,
   `ids.toml` and `builds.toml`): the accessor's shape and the statics its sites load, the leads' classes, the
   groups' table. `read stage=found known_build=… recipe=… hits=… accepted=… statics=… ms=…`.
2. **The managers, by their instances** (`lodestar::Namer`, O92): the image's type information read once, then each
   pass reads the statics' slots and one 8-byte word at each instance, through the guarded copy under the reader's
   plausibility rules. Again every 10 s for as long as a lead is unnamed (the round of 2026-11-22 stopped after 60
   passes, and the world got five), each folded in (`merge`): `read stage=named pass=… tried=… null=… classed=… named=… of=…`. The watch block's
   items carry named, asked and passes, for the launcher's console.
3. **The reader's trial** on T2, a thread of our own as in a v1 start (Reader, FirstReading, Ready): en-gal's `Trial`
   under `ReaderLoop`, each named manager read about ten times a second. `read stage=trial … readings=… same=…
   null=… other=… fault=… torn=… faults=… p99_us=…` every 10 s.
   The trial counts its readings by stage (those made while the characters' manager has an instance are the
   world's) and each manager's empty stretches.
   **The searches by what an object holds** start once a save is loaded (the trial's first reading in the world), or
   three minutes after the trial began: for a lead that has a class of its name and still no static, en-gal's
   `probe::SlotSearch` over the data's slots, one lead at a time, again a minute later while it finds none
   (`read stage=search id=… candidates=… found=…`; one slot names the manager, `by_search`); `lodestar::ClockSearch`
   over the accessor's statics no lead has named; and `probe::RisingSearch` over the data's slots that point at the
   heap (`read stage=searches …`, then `read stage=held clock_passes=… clock_hits=… clocks=… rising_passes=…
   rising_hits=… search_faults=…` every 10 s). T1 makes each search and T2 steps it; a slot search T1 takes back is
   freed two of T2's steps later. The searches, and T1's one read at each instance, read through `QuietSys`, whose
   copy asks first (`AskFirstCopier`): every page of the range must be committed and readable, with no guard page,
   by VirtualQuery; only then is it copied, by ReadProcessMemory on our own process. So a search raises no exception
   in the game and lifts no guard page, whatever a pointer holds (`search_refused` counts what it left alone); the
   trial reads as v1 will.
4. **Two files in `%APPDATA%\EldenNet\probe`**, every 2 s: `lodestar-found.json` (kind `lodestar`, schema 2: the
   finder's numbers, `instances` and `trial`), and, when the names change, `lodestar-table.toml` (`draft_table`: the
   build's table as leads, each entry checked against the image; its `tool_sha256` is zeros, which the review
   replaces with the package's own digest of the DLL).

Numbers, fixed words and the catalogue's labels only (O75): no class's name is written. T1 stays the round's reporter
for the session. On the fake game under Wine (`launcher-eldennet-read`): a first pass before the managers exist names
none, a later one names all eleven, the trial reads them about 340 times in 34 s with no fault, and the fake hub sees
no task of ours.

## Tests

`en_shell_tests` (doctest; Linux with GCC and Clang, and the Windows builds under Wine): settings (the defaults, what
v0.1 reads, `features` and `range` within the core's bounds, a pages' change of a behaviour key, the later tables, each
refusal without its value, the size cap, the probe table only in a probe build), the
log lines (scrubbing a path and a name, a cut line), the rings (order and capacity, C1's newest and gap, C1 under two
threads, C3's triple buffer giving the newest value once and never a torn one, under two threads, the log's ring from
four threads), C4 for the bark slots (a request on `bark_live` or `bark_pool` refused while dormant or gated, and
counted), the safety checks' names, every kind of recording line linting clean
alone and as a file with no name, text or param value in it, and an S0 run's report, ready or waiting, linting clean
with its words.

In the clang-cl build, `eldennet_dll_checks` (`tests/dll_checks.py`) runs ARCH §12.1's greps on `src/eldennet`
(DllMain's body is the load contract's and calls nothing else; no detach branch; every `WINAPI`, `CALLBACK` and
`extern "C"` body starts with `ffi_guard`, and is `noexcept`; no `reinterpret_cast` or `std::bit_cast`; no hook
library's or renderer backend's name; no `IsEnableOnlineMode`; `en_dll_module` on the DLL and `en_shell`), the same
greps but DllMain's on `src/en-overlay`, which the DLL links, and reads both DLLs with llvm-objdump:
`eldennet_instance_marker` their only export, and their imports within `tests/imports.allow` (kernel32 and user32: no
network, no hook API, nothing that reaches into another process; part 12 added graceui-sys's `GetTickCount64` and the
C runtime's `ReadConsoleW`, which Dear ImGui's number parsing brings, and spike.6 the probe build's own heap,
`HeapCreate`; the AI pages en-llm's threads, the C runtime's thread support with them, `GetSystemDirectoryW` for
WinHTTP's full path, and advapi32's token and access-list functions for secrets.toml).

End to end, the fake game's harness runs the DLL under Wine with the real launcher (`ctest -R
fakegame.launcher-eldennet`; `tests/fakegame/README.md`): injected suspended and at the title, a numbers-only recording
that lints clean, the session gate, a build the DLL's own gal/ does not know, a simulated anti-cheat module, a second
copy, a crash and a stack overflow recorded through the DLL's filter, the watcher started under another loader, the
read-only round from settings.toml, the same as the owner runs it (`--read`, no settings.toml: the console's steps,
both files checked by the launcher), and `--read` refused by the release DLL. Without GraceUI, each logs
`connect ok=0 outcome=absent installed=0 looks=1`: the look ends at once. With a test build of GraceUI (CMake's
`EN_GRACEUI_DIR`, the GraceUI folder GraceUI's build lays out), seven cases more (`fakegame.launcher-eldennet-graceui*`;
the spike run's and EldenNet's pages' beside these):
GraceUI loaded after EldenNet, by its own look, on the main path (the pre-flight, the connect, F11's view drawn on the
game's Direct3D 12 frame and hidden again, the world-state provider, and the Mark handed over to GraceUI's hotkey);
GraceUI loaded before it, on the banner path (the banner as one notice, F11's view); another mod holding Pause in
GraceUI, so EldenNet's Mark registers unbound and the launcher keeps Pause; the anti-cheat's notice-only mode; and
Augur's events from the fake game's world and the lifecycle listed in F11's view, their squares counted on the frame;
and the AI pages against a fake model server on loopback (`launcher-eldennet-graceui-ai`): a provider added, a key set,
the self-test from the browser and from the menu, the model list, a provider removed with its key, and the key in no
frame, log line, recording or file. `launcher-eldennet-graceui-talk-paused` pauses AI by the tests' switch with the
first conversation's set-up and a ready model: the ladder held at L2, the talk key opening no box, and the local model
server asked nothing; `launcher-eldennet-realm-release` also checks that the release DLL refuses the switch.
