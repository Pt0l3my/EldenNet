# en-overlay: EldenNet's display layer, through GraceUI

`en-overlay` is EldenNet's connection to GraceUI (ARCH §2.2, GraceUI G15), C++20, MIT: the banner and the pause badge
as GraceUI notices, EldenNet's claims as a world-state provider, its hotkeys (F11 and the development Mark), the F11
debug view, a panel drawn on Dear ImGui 1.93.0's core with no backend, and EldenNet's space: its pages in GraceUI's menu
and browser view (PAGES; GraceUI's G20, D169). It began as the first in-game build's part 12 on GraceUI 0.1
(`docs/eldennet-changes.md` §14 to §18 and §20, D131 to D156, D164 and D165); the pages' first slice (roadmap S11.4.a)
moved it to GraceUI 0.2.5's ABI 1.2 (§19, §23, §24, §26 to §29, §33, §34 and §36). The first conversation (S11.3, part
C; WHY§364) adds EldenNet's own surfaces on GraceUI 0.2.20's ABI 1.5 (§31, §33, §47 to §50): the lower third, the chat
box, the hint and the toasts. Later increments add the call-out box (v0.6) and the rest of its pages.

It reaches GraceUI through `graceui-sys` alone (`third_party/graceui-sys`, vendored from GraceUI at ce48a2c, GraceUI
0.2.202, ABI 1.30, protocol 1.45, whose uploads, flows, map tiles, D298, page keys, D306, desktop of windows, G46, capture bytes, D373, and kept picture in a panel, D434, it does not use; its log, D323, its set_panel_bounds,
D350 (one set of panels for the session, moved in place at each display), its pictures, D369, its pointer, D374
(the box's mouse, proposal 0012 §3.7), its callback for each frame, D259 (Floating Text, O257), its Steam keyboard,
D276 (the box on a pad), its open_page, D375 (the box's sheet opening its settings' page, §3.6), its
menu key in a notice, D393 (the setup's invitation), and its browser view's state and end, D408 (the dashboard with the
game closed, O76), it calls behind their has_cap;
built and tested against GraceUI 0.2.202, ce48a2c; its floor,
0.2.201, for the picture of a size beside its slider (D543, protocol 1.45), which an older registration refuses, with
0.2.190's window that a row's text is changed in, for a character's memories one by one (D511, protocol 1.44), with 0.2.188's own things in the search at the top, the people (D508, protocol 1.43), with
0.2.185's window to choose a custom voice from and the added file's name (D501 to D504, protocol 1.41), with 0.2.184's several files at once (D499, D500, protocol 1.40) and 0.2.171's logs packed in one file, which
the browser saves (D464, protocol 1.39, its answer_file behind the cap "files"), with 0.2.166's example in an empty model name of AI › Models and servers (D448, protocol 1.38), which an older
registration refuses, with 0.2.165's section that is there only while a topic has something for it, a model's picker
beside its server's and an example in a form's field, for the same page (D443 to D445, protocol 1.37), with 0.2.159's page of a journey and a person at once: a family's `of`, a list while no journey is in view and a tab
that is there only for whom it has something (D429 to D432, protocol 1.36), with
0.2.158's wait in its reaction's row, two columns and transcript (D425 to D427, protocol 1.35), with 0.2.154's settings file that the game and the dashboard's program share (D413), with 0.2.153's list
under headings, filters over lists of words, links to another page's row and switch that asks first, for the
Encyclopedia (D409, D410, protocol 1.34), which an older registration refuses, with 0.2.149's
rows that open a call, for AI › Payloads (D400, protocol 1.33),
with 0.2.141's 128 topics a space (D379, protocol 1.32), with 0.2.137's
step's picture in the Journey graph (D370, D371, protocol 1.31: a node's `image`, which an older
registration refuses), with 0.2.135's Journey chains (D368, protocol 1.30: chains, their rows and a private detail
family for the steps' details), with 0.2.133's journey graph (D361 to D365: its parts, its icons and a
family topic on a scoped page), with 0.2.70's rail icons (D277), with 0.2.67's memory pages'
Forget that waits 1 s and their private topics (D274), with
0.2.57's pc_only marks for Workshop (D264), which an older GraceUI does not read, 0.2.56's Copy (D263), 0.2.55's Logs'
Level filter with its own
choices (D262), 0.2.51's browser-only Workshop (D258), 0.2.50's filter bar on Logs' stream, 0.2.49's header switch, Docs' document block and Bug report's prose
field and preview, the profile editor's families, slow commands, editor block and chosen row, on 0.2.17's wait handle;
0.2.36's italic face where GraceUI's folder has it, 0.2.38's word for what pressed a hotkey and 0.2.61's Plain text
behind their caps): its
look for GraceUI and `GraceUI_RequestApi(1)` (`graceui_sys.h`), ABI 1's calls, each behind `has_cap` and the table's
size (`graceui_sys.hpp`), and the headless Dear ImGui helper (`graceui_imgui.hpp`). It links no hook library and no Dear
ImGui backend and hooks nothing (R12, GraceUI's invariant 16); it never links en-core or en-gal, so it can never reach
the game's memory (ARCH §2.3, checked by `en_link_rule`); and nothing in it waits but the look, on T1 (R6).

## Two parts

- **Portable, in every build** (tested on Linux with GCC and Clang too): `view.hpp`, the F11 view's lines,
  `world.hpp`, the world-state claims, `surfaces.hpp`, the conversation's surfaces laid out, and `barks.hpp`, the
  feed and the labels. All are pure, on en-proto and `graceui.h`, which is plain C.
- **The Windows builds** (MinGW-w64 and clang-cl): `overlay.hpp`, the connection, `chat.hpp`, the surfaces' calls
  into GraceUI, and Dear ImGui's core
  (`en_imgui_core`), downloaded at configure time at GraceUI's own pin (the commit of tag v1.93.0, each file by its
  SHA-256) and compiled with GraceUI's `gu_imgui_core` definitions: no demo, debug tools, file, shell or Win32 functions.
  Its warnings are off as third-party code's, but for `en_dll_module`'s two rules, which Clang keeps as errors (the DLL
  links it).

## The connection (`overlay.hpp`)

On T1, after WaitWindow (ARCH §3.2's Connect, and ConnectB on the banner path):

1. **`find`**: graceui-sys's look (`graceui_sys_find`), by module name, an export scan, then `GraceUI\graceui.dll` in
   the game's folder, which it loads, again every 250 ms for at most 30 s. With `GRACEUI_SYS_STOP_IF_ABSENT` (GraceUI
   D164), when nothing answers, no copy is installed in the game's folder and no module is named `graceui.dll`, nothing
   can answer later, and the look ends at once: a start without GraceUI is not held up 30 s. The rule is graceui-sys's
   own, and `installed` in the log is its word for it, on its by-name look too since GraceUI c781a85 (D170; en-overlay's
   own reading of a find by name, WHY§231, is gone). Both load orders work:
   GraceUI loaded before EldenNet is found by its name, and GraceUI installed in the game's folder but not yet loaded is
   loaded by EldenNet (and found by its name if a loader loads it later).
2. **`Overlay::connect`** as `eldennet` (its id and its space's), display name `EldenNet`, its version, its GraceUI floor
   (0.2.149, `en/proto/graceui_pin.hpp`) and the caps it uses: `notices world-state hotkeys hotkey-bindings log` (the
   view's and the Mark's hotkeys are read again with `describe_hotkey` when the player rebinds them on GraceUI's
   Hotkeys page, D210), with the view `panels textures`, with the space `pages browser-view` (and `tiles wake`
   with the game closed), and with the surfaces `wake faces input holder-events display pad-chords hotkey-by plain-text
   pointer open-page on-present world-panels list-panels list-pictures hotkey-release`. GraceUI refuses a list longer than
   256 bytes: each name stands once, and small additions to one that is named (`panel-bounds`, `hotkey-pause`) go
   unsaid. A notice's text past 512 bytes is
   cut on a character's start. The answers: `connected`; `notices_only` (inactive for the anti-cheat, with a handle: the banner
   through `notice` alone, D88); or a failed connect, `absent`, `too_old`, `duplicate_id`, `inactive` (the overlay
   could not start or turned itself off), `refused` or `not_yet`, which leave EldenNet headless (ARCH §10.3's "Overlay
   failed to install"): the DLL logs one line.
3. Connected, with `debug.panel` on: the view's Dear ImGui context (headless, `graceui::imgui::prepare`, Dear ImGui's
   own bitmap font), its atlas registered as a texture before any submit (EldenNet's registration window), a hidden
   panel on the panel layer at the display's top left (24, 24; 680 by 500), and F11 registered as the hotkey
   `debug-view` (D155). A step that fails leaves the view off (the report names it: `no_caps`, `atlas`, `panel`,
   `hotkey`) and the connection as it is. F11 taken first, by another mod's hotkey or the menu key, registers unbound
   (`GRACEUI_UNBOUND` with its id, D164): a success, the view made all the same (`unbound` in the report, and the DLL
   logs it), which nothing opens until the player binds the hotkey on GraceUI's Hotkeys page (GraceUI 0.6); there is
   no other way to it.
4. The Mark's hotkey (`mark`, Pause) when asked for, `register_mark` on T6 otherwise. Unbound (another mod's hotkey
   took Pause first), it is registered with its id and `mark_bound()` stays false: the DLL then never asks the launcher
   for Pause, which stays the Mark (src/eldennet/README.md).

From then on EldenNet's core thread (T6) alone calls the rest, once per wake (at most every 100 ms):

- **`banner(text)`**: one notice under EldenNet's key 1 with a duration of 0, its text replaced in place by a new text
  and withdrawn by an empty one; the same text again calls nothing. It works in the notice-only mode. **`badge(text)`**:
  the pause badge, likewise under key 2. A text is kept as shown only when GraceUI answers ok: `GRACEUI_FULL` (the
  mod's four notices showing, D329) was not shown, so the same text again calls GraceUI, and the DLL records the
  banner's reason and the badge only once GraceUI took them, posting them again at the next wake (WHY§900). The toasts
  (below) and the content's notice do the same.
- **`grace_log(level, text)`**: one line of EldenNet's in GraceUI's log (D323; ABI 1.14, the cap `log`, GraceUI
  0.2.100), shown on GraceUI › Log (D328) as `eldennet <level>: <text>`. Fixed words and numbers only. `not_yet` from a
  GraceUI without the cap and in the notice-only mode, where GraceUI's log is inactive (D88); no change of floor (the
  slot is in ABI 1.11's table already). en-overlay
  writes its own: at connect, what each part asked for came to (`connected: pages registered, conversation ready`),
  the debug view's or the talk hotkey's key taken first, and the faces registered (or none, with GraceUI's answer);
  on T6, at the start of a step, GraceUI's refusals of the view's and the surfaces' submits and panel calls, once at
  the first and at most once a minute after it, with the session's count. A few lines a session, within GraceUI's 32
  at once and 8 a second; never from a present callback (EldenNet opts in to none).
- **`world(flags)`**: the claims (`world.hpp`), sent when they change.
- **`step(status, space, facts, now)`**: `poll` (with a buffer for a space's frames) until GraceUI has nothing waiting,
  passing over every kind it does not use; each hotkey event names its presses since the last; an odd count of F11's
  toggles the view, and the Mark's are counted for the DLL; the space's events go to the space (below). To open, one list is built and submitted
  and then the panel shown, so it never shows empty; to close, the panel is hidden. While it is open, every step builds
  a frame with `io.DisplaySize` the panel's size, `ImGui::Render()`, appends its lists into one GraceUI list
  (`graceui::imgui::DrawList`) and submits it; a frame past ABI 1's bounds is not built, and the view keeps its last
  list. `not_connected` or `inactive` from `poll` ends it: nothing more is called.

The view takes no input (D142): F11 shows it and hides it.

## The conversation's surfaces (`surfaces.hpp`, `chat.hpp`; NPC §5, §8.6, §10)

- **Laid out, in every build** (`surfaces.hpp`, pure): en-proto's `UiModel` as draw lists in GraceUI's own form (D76:
  Dear ImGui's vertex layout, 16-bit indices, a command per texture and clip, within ABI 1's bounds). The text is
  GraceUI's faces only: each glyph's quad from a glyph table, emitted on the shared atlas's texture id and scaled from
  the size GraceUI baked it at to the surface's size at the content scale (NPC §10.1's sizes at 1080 lines); solid
  shapes on a 4 by 4 white texture of EldenNet's own, the box's ground and frame and the hint's key box with rounded
  corners (GraceUI's own radii from its token file, a card's 4 px and a control's 2 px, scaled: a fan of points a
  corner and a half-pixel fringe each side fading to nothing, as Dear ImGui's anti-aliased shapes; the sides cover the
  pixels a square rectangle does). The lower third (a name line in gold, upper case, +0.08 em, and two wrapped lines,
  with a shadow; the card's "…"; no ground, as NPC §10.1 has it), the box (proposal 0012 part 1: 0.46 W, attached to
  the bottom edge, 6 rows of 28 px; each line's game time in its column, its speaker and listener in Noto Sans
  SemiBold, "You" in blue, its words wrapped under them, the Tarnished's in the italic where GraceUI has it and upright
  otherwise, a waiting line greyed; a line whose addressee is being picked with its listener's dots in muted grey, none
  before 150 ms and one more each 300 ms to four, their room kept, and at the pick the name fading into their place
  over 120 ms, when the line comes back with it, the first row's words at their place past the name from the first list (no
  slide: GraceUI's GR60), the wrap kept, built a step ahead as every fade of the box's is (a pick known before the dots shows at once; S13.2.h); a "THIS SESSION" rule after the earlier sessions' lines; the top's fade, a thumb
  and "Latest ▾" while scrolled back; the hints row; the input with its selection and caret, scrolled so the caret
  shows, or the placeholder, "Speak to …" or "No one hears you"; the names in hearing at the foot, the partner first in
  SemiBold, "+N more" where the row runs out; or the strip alone; the lower third lifted 16 px above it while it is
  up), and
  the hint ("[B] Speak — …", B the talk key's default since O153, its key boxed in the words describe_hotkey gives,
  under the marker's diamond, at (0.50 W, 0.68 H): no render feed yet). The fades are stepped at T6's pace (120 ms in, a
  120 ms cross-fade, 350 ms out), and a Speech page's first submitted frame, never transparent, is the one PageShown
  names (WHY§364 (3)). Toasts are GraceUI notices under EldenNet's keys 3 and 4, each id posted once and let go when the
  model no longer lists it; a toast GraceUI answered full frees its key and is posted again while listed (WHY§900).
  The box's input mapping: Enter and the pad's A send, Esc and the pad's B close, Tab skips, PgUp and PgDn (held, they
  repeat) and the pad's LB and RB scroll the history by a page (the rows less one), the D-pad's up and down by a row,
  End returns to the latest (at the latest, the editor's End), the rest to the editor; sending and opening return to
  the latest, and lines that come leave a scrolled view where it is; the holder's end by its reason; the opening key's
  own character within 100 ms swallowed (NPC §5.1). The hints at the box's foot are the keys', or on a pad its buttons'
  (`BoxHands`): A Send (Type while the line is empty and a keyboard can come), B Close, LB Earlier, Y Settings.
- **Through GraceUI, on T6** (`chat.hpp`, Windows): at connect, in the registration window, the white texture and
  GRACEUI_FACE_SCALED faces of the type GraceUI's Plain text asks for at connect (O134; ABI 1.9's `plain_text` behind
  `has_cap("plain-text")`, GraceUI 0.2.61's D268, so an older GraceUI gets the serif), the DLL reading from GraceUI's
  folder only the files that type names (`surfaces.hpp`'s `faces_of`; too late after warm-up: then GraceUI's notices'
  face): the serif's, GraceUI's own EB Garamond (30 px) and Noto Sans (18 px), and its EB Garamond Italic (30 px)
  where the folder has it (GraceUI 0.2.36, D241; none below it, and the Tarnished's lines are drawn upright); or Plain
  text's, Noto Sans Regular for the text (30 px) and for the hints and the hint (18 px), and Noto Sans SemiBold (20 px)
  for the page's name line, as GraceUI's menu takes SemiBold for its titles (D267), the Tarnished's lines told by their
  colour alone (no sans italic ships); in both, Noto Sans SemiBold (17 px) for the box's names (proposal 0012 §3.2):
  four of the eight faces EldenNet may register (D139, graceui.h's GRACEUI_FACES_ELDENNET since 0.2.39); a change of
  Plain text in the session is noted, and waits for the next launch
  (no face registered after warm-up, GraceUI's invariant 11); the F11 view keeps its own face. The hotkeys `talk`
  (B, with the pad chord D-pad Up then View behind `has_cap("pad-chords")`) and `skip-page` (Tab), named "Talk" and
  "Skip the page";
  both paused (`set_hotkey_enabled` behind `has_cap("hotkey-pause")`, ABI 1.11's D280) from connect on and wherever
  nobody can be talked with (`keys_live`, world.hpp: anywhere but in a world with the HUD up), so that there the game
  gets them, a character's name among it;
  `wake_event`'s handle behind `has_cap("wake")`. Then, from poll: the talk hotkey opens (OpenChat, by the pad chord
  where GraceUI's `hotkey_by` says the chord alone pressed it, behind `has_cap("hotkey-by")`, 0.2.38's D243; by the key
  otherwise, and the key's own character swallowed only then), Tab skips, the display's event sizes the three panels
  (one set for the session, each moved in place with `set_panel_bounds` behind `has_cap("panel-bounds")`, ABI 1.15's
  D350, the box even while it holds input; before it, or if GraceUI refuses the move, a new set for each display while
  the mod's 16 panels last, none while the box holds input; the choice's and the lines' panels alike), and a hotkey
  changed is described again. Each holder's events go to the grant they belong to, in grant order (D176's order: an
  old holder's end before the next one's events), not to whatever holds now; GraceUI gone or inactive while a holder
  holds tells the core the box or the choice closed (InputLost), once. `Overlay::show(model, now)`,
  after the core's step: each panel submitted at most every 100 ms (the box's first frame at once), shown once it holds
  a list; the box's own panel shown, then `request_input` with GRACEUI_INPUT_EVENTS for the keyboard and the pad, and
  the mouse too when the talk key opened it and GraceUI has the pointer (proposal 0012 §3.7, O218 (a)): the pointer
  starts at the input row's right end, Ctrl held gives the mouse to the game (set_input_wants), the beam shows over the
  input, the wheel scrolls three rows a notch, and a click (a left press and its release on the same thing) does §3.8's
  deed; granted, the holder's events go to the box's own headless Dear ImGui (the line's text, caret and
  selection; NPC §8.5's 240 characters), the caret set for the IME; refused and not now answered as Close with the
  holder's id or the reason; the model closing the box answered as Close{Shut} with the draft; a line being written told
  as `Typing`, at most every 10 s, so that no box closes as an idle one under the player's hands; a fault releases input
  first. Opened by the pad, the box asks GraceUI for Steam's floating keyboard beside its line (`pad_keyboard`, one
  line, behind `has_cap("pad-keyboard")`; D276), and A on an empty line asks again, for Steam takes it away at its
  Enter; its words come as keys, and GraceUI takes it away when the hold ends. Where Steam shows none
  (GRACEUI_UNAVAILABLE) the empty line says how to type. Each answer is logged at Debug (`chat what=keyboard`).

## Own-initiative lines: the feed and the labels (`barks.hpp`; NPC §10.1, §10.3, §10.4, §10.7; DESIGN §9.5; v0.4)

- **Laid out, in every build** (`barks.hpp`, pure): the model's `barks` (en-proto's `BarkView`s) and the newest render
  feed (ARCH §7.4) to one draw list in GraceUI's form, on GraceUI's glyphs as the other surfaces are. The feed: at most
  three lines, "Name: line" (the name in gold, the line in ink), the newest at the bottom, from 0.03 W with its bottom
  at 0.70 H and 0.30 W wide, each held 4 s from its first frame and faded over 350 ms; it needs no camera. A line whose
  surface is Label also gets a label while the render feed is fresh, has the camera and has its speaker's head (it waits
  up to 250 ms for the head, and for a first render feed while the camera group reads, since the task stamps one only
  while the core tracks someone): at most two at once, none while a page is up, its anchor the head plus 2.0 m up,
  projected by the camera (the reading of the matrix the header states, until S1 confirms it), on screen within |ndc.x|
  <= 0.97 and |ndc.y| <= 0.95 with a switch held 150 ms first, drawn as Floating Text (below), nearest first, held its `hold_ms` and faded over 350 ms, and never naming its speaker. Off
  screen within 12 m it is an edge chevron with the name, 3% in; beyond 12 m at the line's first frame the line is
  dropped (`BarkDropped{Offscreen}`), and later only its label is hidden. A first frame past the deadline is never drawn
  (`BarkDropped{Late}`); a line let go of while shown fades over 300 ms, and one let go of unshown goes at once and is
  never taken again. Every size is times the display's content scale, and the colours are sRGB, which GraceUI composites
  in HDR (NPC §10.7). After warm-up a frame allocates nothing: a line's text is laid out once, as it arrives.
- **Drawn through GraceUI** (`chat.hpp`, Windows): `Overlay::show(model, now, camera)` draws them on a panel of their
  own, the whole display on the hud layer, made at the first line and again for a new display, submitted at most every
  100 ms as the other panels are, and hidden when no line is left. A line's first submitted frame raises its
  `BarkShown{id, t_ms}` (T6's mono clock, which the core and the render feed's stamp share), and the stage's drops
  their `BarkDropped`; `take_bark_notes()` says what each line had at its first frame (a label, a chevron or the feed's
  line alone), for the DLL's log. The feed and the chevrons are drawn at T6's pace; the labels are Floating Text's.

## Floating Text (`floating.hpp`; O257, NPC §10.3)

What people say stands over their heads: the pages of a reply, the "…" while they think, and the lines they say of their
own accord. `features.labels` switches it, and Settings › Interface sets its size (75 to 200 %), its height (-1 to 2 m)
and whether the name stands over it (`Style`).

- **Two threads.** T6 lays the words out ten times a second into a `Sheet` (at most four blocks: their glyphs, whose head
  each is over, how strong it is now and 100 ms later). GraceUI's present thread asks `Follower` for each frame shown
  (`set_on_present`, D259, on a panel of its own), and `Follower` puts each block over its head there. Both the sheets and
  the render feeds reach it through `en::proto::Latest`, a triple buffer: no lock, no wait, no allocation.
- **When.** The words stand where the head was one game frame ago (`kBehindFrames`), between the two camera readings on
  either side of that moment. The frame on the screen shows the game a little behind its newest step, and a frame an
  upscaler makes shows a moment between two of them; with the newest reading alone the words would tremble. A head that
  jumps half the screen from one reading to the next is a cut, and the words go there at once.
- **Where.** 2.0 m and the height setting over the speaker's place, centred; whole inside the screen, 3 % in; a block over
  another slides clear of it. The size is 26 px at 1080 lines, times the size setting, the display's content scale and
  `barks::size_at` for the distance (from 1 at 5 m to 0.6 at 40 m), never in steps. Nothing fades with distance within
  20 m.
- **A page's place** (`PagePlace`): over the head while its speaker is on screen within 25 m, else in the lower third,
  with 150 ms held first and a cross-fade of 200 ms. A companion with no body, a GraceUI without the callback and Floating
  Text off all leave it in the lower third.
- **If the present thread stops drawing** (a sheet no frame took within 300 ms), pages go to the lower third, until its
  frames come again. The DLL's log says it all: `floating page= state= body=` at each change, and
  `floating_run frames= moved= spent_us= mean_us= gap_us=` once the words have gone.

## The F11 view (`view.hpp`)

Its first line is a ribbon, "EldenNet developer view (F11 closes it)" (PAGES SP8), then EldenNet's version and build
label; T1's state and discovery's items and passes; en-core's phase, level and banner, the gate (open or closed, and
why), Dormant and the badge; the task's snapshots, its p99 and read mode; each read group's state from the newest
snapshot (`ok`, `untested`, `tripped`, with its hard faults), the groups C2 reported tripped, the copies and the faults
by kind; the Marks and who stamps them; GraceUI's version; then two lists, each the newest first with its ages:

- **Augur's events** (DESIGN §14's "live events with audiences"; roadmap S10.2.d), the last ten, under a heading with
  how many there have been: each line a square of its source's colour (blue the lifecycle's, green the world's, amber
  EldenNet's own pipeline, none in v0.1), its age, its kind, its class (`P`, `K`, `T`), its subject (`player`, `mute`,
  `persona:<index>`, `card:<index>`, `none`), its reason (Augur's `reason`, en-augur's `words.hpp`: `place 6100100`,
  `hard`, `Victory`, `active`, ...), a K event's merges (`x3 merged`), and its audience: the radius, how many rows, the
  first row (`p12.direct`) and how many more (`+2`). An event never shows a handle, a key, a name, an HP fraction or a
  distance;
- **en-core's changes**, the last five: the ladder's and the lifecycle's moves (DESIGN §14's "ladder"), kept beside
  Augur's lifecycle events because they hold what those leave out (the gate's reason, the banner, the badge).

T6 keeps both lists in rings of fixed size (`NewestRing`), which the DLL fills after each step of the core and copies
into the view's status, a fixed snapshot: nothing is allocated for them, on T6 or on GraceUI's present thread. The view
holds no game text: every word is the name of one of our own enums (Augur's among them) or a word of the view's own,
each checked again as it is written (letters, digits and `_.+-`; anything else `?`), and the rest are numbers. It is 32
lines of Dear ImGui's own 13 px font, 2 px apart, in a panel of 680 by 500.

## The world-state claims (`world.hpp`)

From what v0.1 knows: the title and loading from en-core's phase; multiplayer when the badge is up or the gate closed
for a reason of the session; the anti-cheat from Safety's check and T10's; danger as en-core says it, in a world
(`Conversation::danger`: the player down, a boss, locked on, in a fight, or health lost in the last 3 s). Riding or a
hostile that is only near closes the chat box (NPC §5.4) and leaves the menu alone. One is a stand-in: a game menu, until
NPC §5.8's menu read, is the HUD's pop-up menu state, in a world. The game's own text entry is not read in v0.1.

## EldenNet's space (`space.hpp`; PAGES, GraceUI D160, D169)

- **One source**: `pages/space.toml`, in GraceUI's page format (eldennet-changes §19): the rail of PAGES §4.2.1 in its
  order (a category with no page yet holds none, and GraceUI shows no empty category), the pages (Home, System ›
  Status and Logs, Settings › Developer from the first slice; AI › Models and servers, the one page that sets up who
  runs the models, since 2026-12-24, in place of Providers, Models and Self-test), its topics (`settings`, `status`,
  `errors`, `system.status`, `logs`; `ai.status`, `ai.where`, `providers`, `selftest`, `ai.budgets` for every job's
  fixed budgets, `ai.pools` for Combat lines' state and kinds, and `ai.choices.providers` for every job's picker), its
  commands
  (`settings.set`, `settings.reset`, `selftest.run`, `models.list`, `providers.add`, `providers.use`,
  `providers.remove`, `providers.key`, `pools.prebake`) and the settings whose home is there (`debug.panel`,
  `debug.record_sessions`, `debug.log_level`; `ai.where` and, under Who does what, the owner's five jobs (2026-12-24):
  Dialogue, Combat, Target selector, Actions and Memory, each its provider, `slots.<slot>.provider`, which is all it
  needs, and under Advanced a name for its model, `slots.<slot>.model`, by default the job's own title; and
  `pools.max_jobs_per_session` under Combat lines). `python3 -I tools/pages/build.py` writes `pages/pages.json`,
  `pages/settings.json` and `src/space_data.cpp` from it (`--check` in CTest); every page ships in the increment
  EldenNet registers or an earlier one (D173).
  Every word a player reads there is a draft for review.
- **With the game closed** (O76; proposal 0014 §7): a second set of page data, `pages/off_game/pages.json`, built from the
  same source by `pages/off_game.toml`, which names the pages, tabs and sections left out and the words that read
  otherwise, and adds the saved characters: a table on Home and the scope's choices (`saved.hpp`). `Options::closed`
  picks it. A name in that file the source no longer has fails the build, and `tools/pages/test_build.py` tests it.
- **Registered at the connect** (T1, eldennet-changes §23 item 1): `Options::space_views`, both views on the main path,
  the game's alone on the banner path (PAGES §4.4); `Report::pages` is register_pages's answer, and the log's connect
  line says it. Without the `pages` cap, or in the notice-only mode, nothing is registered.
- **Served on T6** (`Overlay::step(view, space, facts, now)`): poll with a buffer of GRACEUI_FRAME_FROM_PAGE_MAX, a
  WATCHED or UNWATCHED frame to the space, each COMMAND answered at once and exactly once with what `Space::command`
  answers (`internal` if no space can), every other kind passed over (the display's among them), then what
  `Space::collect` has for the watched topics published.
- **Projections only** (PAGES §3): each body is built from `SpaceFacts`, EldenNet's own enums (the DLL maps en-core's
  and en-gal's, a switch each), numbers and words, never game text, flags, stages, prompts, model text, paths or names.
  Absence is silent: a fact EldenNet lacks is left out. `status` is the top bar's lamp (`word`, `tone`, `reason`,
  `page`; no lamp while EldenNet is starting; "Ready to talk" in moss at L4 and "Ready to talk, in part" in ember at L3;
  "Waiting for a model" in ember or "AI paused" in glint at L2; and, dormant over L2 to L4, what it waits for, in glint:
  "Paused online", "Off for now", "Waiting for a character", "Loading" or "Checking") and Home's How it stands
  (`sentence`: the reason in full, with how to end a pause, and with the game closed whose memories the pages show and
  what can be done there); `errors` Home's Problems (`checks`: the
  failed start in the banner's own words with its fix, a read group stopped, a refused settings file);
  `system.status` System › Status's Health (`items`), EldenNet's parts and the read groups in one list (`checks`: what
  failed, then what wants a look, as a group this game build has no place for, then what waits, the groups not tested yet
  on one line, then how many others pass), those that pass by name
  (`passed`, the folded section What passes: the start, reading the game, the core, the anti-cheat watch, the log, the
  recording when asked for, GraceUI, and each group read; a refused providers file stands above with why in words and
  its line) and the Compatibility tab's versions and how EldenNet started (`compatibility`; each member by GraceUI
  D185's `props.field`); `logs` the log's own lines (500
  held, from T1's first, scrubbed again of a SteamID64's shape, PV5), each row `{seq, time, line, level}`, its level the
  logger's own (`error`, `warning`, `info`, `debug`; `trace` for a later logger's), never read from its text. The AI
  pages' (`SpaceFacts::ai`, en-overlay's own `AiFacts`, which the DLL maps from en-llm): `ai.status` the one sentence
  AI › Models and servers and First light's step lead with while something stands in the way (inactive, in the
  banner's own words, O95; AI paused; a refused providers file; nobody to run the models yet, by where the player has
  them run; a server that waits for its key, refused it, or does not answer, or wants a model's name where a job
  has only its title; no healthy model for Dialogue; the
  gate), with Dialogue ready the first server in trouble and the jobs it does, or a job whose model rests, and an
  empty sentence, which draws nothing, when nothing does; `ai.where` {`cloud`, `own`}, which cards the page shows;
  `providers` two tables, `services` in the cloud, those of the presets offered with their key's field before they are
  added, and the player's `own` servers: name, key (the row's secret, D194 and D197, its cells "set", "refused" (its
  last call refused for its key, or for want of one), "none" (no key's place and none asked for, or http:// on another
  computer) or "", never a key), How it stands in the lamp's tones and in words (what it waits for, that it is asked,
  that it wants a model's name, why it failed, or how quickly it answers), its models (the one a local server holds loaded, or their number; never an
  id shaped like a path, PV5), its address (here alone, PV2) and, in the row's drawer, the jobs it does and when it
  last answered; three actions a row (D192): Look again, Use for every job, and Remove, the last two confirmed;
  `ai.budgets` Limits, the page's last table: a row per job, its fixed budgets from en-llm's slot table;
  `ai.pools` Combat lines' (PAGES §4.6.2; en-proto's `pools.hpp`, from `Core::pools_view`): its state in
  words (the first that holds of the core's order, then the session's batches and the moments that failed twice) and a
  table of every kind of character that may speak, met or not (G5), with its moments ready and their lines, "Not met
  this session" for one not read in it, then of each named character who fights, only once met on this journey (SP4);
  never a line, a key or a prompt, and nothing before the DLL fills the facts.
  `pools.prebake` is its "Write lines now", refused (not_now, in words) while AI is paused, with no provider, the
  gate shut, the pools closed, unavailable or off, or not at rest (held, a conversation on a local model, a fight),
  busy while it runs, else handed to the DLL (`AiRequest::Kind::Prebake`), which gives it to the core in that wake;
  `selftest` Try every job's: a sentence, then a line per job with how it went in seconds and words, by what the job is
  for (a reply's first words, a decision's whole answer, only that it comes for what is written in the background),
  nothing before the first run;
  `ai.choices.providers` every job's picker's choices (D193), the providers but one whose key was refused, by the names
  the player gave them; with nothing to offer it says why in the topic's `empty`. A model's name is a text the player
  may type, refused where it looks like a path (`pickable`: a backslash, a leading '/' or '~', a drive's letter, a home
  folder; PV5). Never a key or the model's text. `space.state`, GraceUI's framework topic (GraceUI 0.2.7, D188): Home and the AI pages greyed at L1 with
  the banner's own words (PAGES §4.4, O95's one form), nothing greyed otherwise (at L2 every page stays usable, led by
  `ai.status`). Blocks whose topic can publish nothing for them carry `props.empty` words (D186): Home's Problems "No
  problems.", System's read groups before the first reading, the AI pages'; Logs' tail is newest first
  (`props.newest_first`, D187), in game too since GraceUI 0.2.50 (D257: the newest 200 rows, from the same frames as
  the browser's, so scrubbed alike), with its filter bar (D257): Level, a filter on each row's `level`, and Find in the
  log, a search in its lines, in both views over the rows each holds, in place of PAGES' level tiles; no sort. Since
  GraceUI 0.2.55 (D262) the Level filter names its own choices in the owner's words (O133): Errors, Warnings,
  Information and Details (`error`, `warning`, `info`, `debug`; no trace, which v0.2 never logs).
- **One command path** (GraceUI's invariant 3): `settings.set` (the key known, not locked, the value of its type and in
  its bounds or choices) and `settings.reset` (a key at once; a page or every setting only with `confirm: true`,
  D173), each refusal by its code, with words in `detail` where the code says too little; nothing while the settings
  file the player wrote was refused at the start. A secret is held and published as its status alone; one with a space
  or a control inside is refused. What a command changed is taken by the DLL (`take_changes`), which applies it and
  writes settings.toml, or for `ai.where` and a job's pick providers.toml (refused while providers.toml is). A job's
  provider must be one of providers.toml's whose key was not refused: chosen while it listed the job's model, it is
  one change, that model on it; otherwise it waits in the space, shown on its row, until a model of its list is chosen
  (nothing written meanwhile; dropped by a reset, by the job's own provider chosen again, or when the provider goes).
  A job's model must be one its picker offers (a model its provider listed, `pickable`), and is one change, `Change`'s
  `provider` saying which. A job's fallback likewise, on its card's last two rows, only for a job with a model of its
  own (not one that borrows another's): its provider waits until its list holds the fallback, and the fallback is one
  of that provider's models (else the job's provider's), never the job's own model there; one change of
  `slots.<slot>.fallback`. A reset of a job's provider or model row clears its pick (one change, an empty model), its
  whole table, so the preset's provider, model and fallback hold again; a reset of either fallback row clears the
  fallback alone (one change, an empty fallback); with no pick, a reset only drops a provider waiting. A picker's
  Default (GraceUI D199, the value "") is the row's reset. The rows follow the facts' `revision` (`sync`), and the
  settings body's `changed` (GraceUI D198) names a job's provider and model rows only while its table in providers.toml
  gives a model (`AiSlot::picked`), its fallback rows while it gives a fallback (`AiSlot::fallback_picked`), any other
  row while its value is off its default. The AI pages' commands are
  answered at once and handed to the DLL (`take_requests`, each an `AiRequest`): `selftest.run` and `models.list`
  (`id` for one row's Look again; only with a provider, while the gate is open and not while a try-out runs, `not_now`
  in words); `providers.add` with the form's `base_url` and, if the player likes, a `name` (1 to 40 characters, no
  provider's already; the address checked by en-proto's `check_base_url`, which takes it as a program's page gives it,
  each refusal in words, never logged; `http://` to this PC, or to another PC of the home network by a literal private
  address, O98 (a), as a server of the player's own with no key); `providers.use` with a row's `id`, which gives it
  every job (a service's own preset, or the model a server holds loaded, else its first that writes text);
  `providers.remove` with a row's `id` (destructive, so `confirm_required` without `confirm: true`, D173, D192; the
  jobs it did go to another one, if there is one); and `providers.key` with a row's `id` and `value` (D194: an offered
  service is added with its key; empty clears it; refused, in words that never echo it, for a provider whose key is an
  environment variable's, whose address is http:// to another computer, a home server's included, or whose row reads
  Not needed; the frame's copy of the value overwritten, and the poll buffer's after each command). An argument of the
  wrong type is refused as `invalid_value`. While EldenNet is inactive only what would send something is refused: the
  player's files can be set up for the next start (the owner's first play, 2026-12-24).
- **What it publishes and when**: nothing for a topic nobody watches; a state topic when it is watched (again for each
  new watch) and when its body changes, no oftener than its rate (`status`, `providers` and `selftest` 4 a second,
  `payloads` and `traces` twice a second, `system.status`, `system.performance` and `usage` once a second, the
  rest on change); the logs stream
  from its oldest row held, in batches of 100, then each new row once a second.

## The Characters pages and the profile editor (`characters.hpp`; PAGES §4.6.4, NPC §4.7; S7.2.b)

On GraceUI 0.2.22's topic families, master list, slow commands, editor block and chosen row (D215 to D218), registered
in `pages/space.toml` like every page (its 0.2 increment, where PAGES ships Named NPCs in 0.3: the owner wants profiles
edited now) and served by the space, which owns a `Characters` for them:

- **Characters › Named NPCs** (`characters.named`), scoped by the Journey (O239, which moved Characters › Playthrough
  into it): the roster as the page's master list, `named.journey/<journey>` (a table, a row per profile EldenNet voices:
  its key, `persona.<id>` as WHY§387 has it, its first-meeting name and its role, under its group's heading, "People you
  have met" those met on that journey), and `named.list`, the same with no journey to choose, over the title. Somebody
  met whom no row is of has a line of their own, `met.<id>`, by the name the game shows; so has one met under a name
  their row does not have, since one line for both would tell that they are one person (SP5). The chosen row's tabs,
  each left out where the row has nothing in it: **How they are**, the family `met/<journey>.<key>` (their state from
  perception alone, the meetings, how they stand to the player, and the land's news come to them), empty for anybody not
  met on the journey, and taken back when another save is loaded; **Profile**, the family `named` (a key-value list of
  `public.summary`, `public.role`, the `subjects` and our labels for its way of speaking and its news temperament: SP1's
  fields alone); and **Your notes**, an editor block over the family `profiles`, open on an earlier journey too, since a
  profile belongs to none.
- **The editor's document** (`profiles/<key>`, D217): the four fields a layer may set (NPC §4.5): `instructions`
  (prose, 35 words, 210 characters), `subjects` (a list of 8 at most, 10 words and 50 characters each), `register` (a
  choice of NPC §3.3's five, by our labels) and `reply_words_max` (10 to 60), each nullable, null where the layer leaves
  it to the shipped profile, with the shipped value beside it as its `reference`; its revision (the layer file's `rev`),
  and `saved: false` while there is no such file, so that nothing offers to restore or reset it;
  a state line (Not written yet, Saved, Saved with warnings, Updated since you wrote this, Not loaded, Newer file); the
  draft's help naming the provider, or `draft_blocked` saying why it cannot run now. A newer file's fields are locked.
- **Commands**: `profile.check`, `profile.save` {target, rev, doc}, `profile.reset` {target, all, confirm},
  `profile.restore` {target}, and `profile.draft` {target, notes}, the space's one slow command (D216). Each is checked
  at the space's entry point (a row's key, a whole revision, the doc's four fields of their kinds, a list item's text
  taken from `{text, key}`, the notes within 400 characters and not blank, a reset confirmed and of a layer that exists,
  a draft not blocked), then handed to the DLL as a `ProfileRequest` with GraceUI's reply handle (`Space::command`'s
  third argument). The DLL answers through `Space::answer_profile` (messages {field, item, level, words}; a save's
  `chosen` row; a draft's `{draft, notice}`), and the Overlay hands each answer to GraceUI once (`answer_later`, and
  every step before it publishes, so a save's answer comes before its document's new revision).
- **Published** like every state topic: the list and each watched member on change, nothing unwatched, and a member
  whose row is gone not at all. A watch of a member is logged as its family and its key (the log takes words alone).
- **Sensitive** (protocol 1.8, D221; S11.4.e): `providers.add`, `providers.remove` and `providers.key` are marked, and
  the settings `debug.panel` and `debug.record_sessions`; GraceUI refuses them from a paired device before EldenNet
  sees them. An older GraceUI reads past the marks (it has no devices to refuse).

## Content packs (`content`; PAGES §4.6.9; S11.4.a)

At the rail's foot after Settings, a category of its own marked `foot` (PAGES §4.2.1; protocol 1.10, GraceUI D248),
pinned under the rule there in both views; increment 0.2, both views; read-only: no command, no header action (no
content editors, D2). One topic, `content`, a member per section (GraceUI D185's `props.field`), built from
`SpaceFacts::content`, en-proto's `ContentView`, which en-core's `record_load` fills on each load of the content and the
DLL keeps on T6 (null before the first load: an empty body, each section's own words):

The sections stand in this order: Your overrides, Turned off, Reloads, Shipped content.

- **Shipped content** (`shipped`, one sentence): EldenNet's version, the shipped cast's counts of personas, character
  profiles and cards (a count of none left out), what characters know and the event rules by name, never counted (SP5),
  and whose words they are.
- **Your overrides** (`overrides`, a table, the refused files first): each file of the overrides folder by its path relative to it (PV5:
  `shown_path`, checked in en-core and again here; anything else on a row "Other files"), its state (Loaded, Refused,
  "Refused: the earlier version stays in use", "Not loaded: another file was refused", or Not read for a file the DLL
  left out), and a row per problem with its line
  and the content layer's fixed words, which name a key's path and never a value of the file.
- **Turned off** (`off`, a key-value list): disable.toml's personas and cards by id, its knowledge entries, triggers and
  rules by count, each left out when empty (v0.2's content layer turns off personas alone).
- **Reloads** (`reloads`, a table): each load this session, newest first (20 at most): its time since the start, what
  it read (the shipped content and the overrides at the start, the overrides again after a file of theirs changed) and
  its result in words (loaded, with its warnings; or refused for its problems, the content loaded before
  staying in use or none in use).

The Plugins page, and Content packs' link to it, wait for 1.1 (D104): absent until then.

## Docs (`docs`; PAGES §4.6.9; S11.4.a)

At the rail's foot between Settings and Content packs, marked `foot`; increment 0.2, so drawn in game too (PAGES has it
in the browser at 0.2 and in game at 0.6, but the page format cannot keep a page out of one view: GraceUI's
eldennet-changes §77). A master page (D215): the list `docs.list` (columns Document and What it is for, a row a document,
`{id, title, about, headings}`; `about` is the draft's line in `docs/README.md`'s table) with the list's own search on
its titles and its headings, which no column shows (D250), so no body is ever searched; and one section holding the chosen row's document, `{ kind = "document", topic = "docs" }`
(D251), the member `docs/<id>`, `{title, blocks}`. No command.

The eleven documents are the drafts in `docs/`, in `docs/README.md`'s Markdown subset, converted by
`tools/docs/build.py`
into `src/docs_data.cpp` (`docs.hpp`'s `bundled_docs()`: each one's id, title, headings and body as nlohmann/json writes
it), so nothing reads them from disk at run time and nothing is fetched (PV6). The converter fails, naming the draft and
its line, on anything outside the subset (HTML or angle brackets outside code, an image, an address, another emphasis, a
nested list, a block with no blank line before it, a mark in a table's cell or a heading, a line over 120 characters),
on GraceUI's limits (64 KiB a document, 400 blocks, 2000 characters a paragraph, item or note, 120 a heading, 16 KiB a
code block, 100 items, 8 columns, 200 rows) and on a link to a document or a heading that does not exist; CTest runs it
(`en_docs_build`, `--check`: the file is what the drafts build) and its tests (`en_docs_tests`, invented drafts each
outside the subset its own way). About's slots are filled when the space publishes: `{eldennet_version}` EldenNet's
version, `{graceui_version}` the GraceUI connected, `{build}` the build's label (`SpaceFacts::label`, EN_VERSION_LABEL);
a row whose slot has no value is left out. The list and each document are published when watched and not again (they are
bundled), About again when its slots' values change.

## Tools › Bug report (`tools.report`; PAGES §4.6.8; S11.4.a)

Tools' first page in 0.2 (Workshop, below, is in the browser alone; Event monitor comes later), increment 0.2, both
views: a preview, with Copy and Save (GraceUI D263). Two sections:

- **What happened**: a form (`report.build` {what}) with one prose field (D251), 2000 characters at most, its caution
  in the section's description. The space keeps the words in memory for the report alone (`Space::report_what_`):
  spaces round them taken off, a CR LF as a line break, masked by what the DLL knows (below), then scrubbed as the log
  is (a SteamID64's shape, a word shaped like a path or a local address "redacted"); a control character other than a line break or a tab, or more than 2000
  characters, is refused in words and the words kept as they were; an empty field clears them. Every copy but the
  preview's is overwritten, the frame's too. The command's note names the command alone, so the log never holds them;
  they reach no recording (the pages' commands never reach the core), no other topic and no file but the saved report.
- **The report**: `report_preview` on the topic `report`, `{parts: [{id, label, optional, included, fields}]}`, in our
  words and numbers, from what EldenNet already has in plain data: What happened (once there are words); Versions
  (EldenNet's, the build's label, GraceUI's and the floor, the game's build, what started it); State (the lamp's word
  and why, the start, the offline gate, the reading, the read groups' self-tests and those stopped, Home's problems,
  the AI's lead, the log, the recording, the session's length); and three optional parts, switched by `report.part`
  {id, on} (declared, never a file command): Settings (whether settings.toml was read, each setting the player changed as the
  file holds it, in the mono face, and how many are as shipped; never a secret, and a value shaped like a path left
  out, PV5), Content (the
  counts of Content packs: personas, cards, the overrides' files by state, what is turned off, the loads and the last
  one's result, the player's own notes on characters counted, never shown) and Recent log (its newest 30 lines with
  their clock, scrubbed again, in the mono face). A part left out stays in the body, its `included` false: GraceUI draws
  it in the muted ink with its fields hidden. Never chat or model text, a key, a SteamID, a path, the Windows user
  name, the character's name or a local address (PV5, PV7). Published at most once a second (its readings' count and
  its log's lines change at every wake), and at once after either command.
- **Copy and Save** (`share` on the block; roadmap S11.2.bp's EldenNet side): the body's `share`, `{text, file}`, is the
  parts that are in as plain text, in the preview's order, and `eldennet-report-<day>.txt`; or `{blocked}`, one sentence
  that says why there is nothing to share: no word typed yet, or a part that holds what a report never does. Two steps
  keep the player's own out. Every foreign text (the words, a setting's text, the log's lines) is masked on its way in:
  `ReportGuard`, the DLL's (`src/eldennet/win/report.cpp`), replaces each configured key, the names the PC knows its user
  and itself by, the playthrough's name and the host of a server of the player's own; then `report_scrubbed`, by shape.
  After that `report_never` looks at every field that is in for a Steam account's number, a path, an address or a key,
  EldenNet's own words among them: it is there for a mistake of ours, and it refuses, never mends. GraceUI copies in both
  views and downloads in the browser, without a word to EldenNet. In game its Save sends `report.save` (sensitive: never
  from a paired device): the DLL's log thread writes `%APPDATA%\EldenNet\reports\<file>`, or `-2`, `-3` beside others of
  the day, never over one, and the answer's `detail` names the file (`Space::report_saved`).

## The session's model calls, Home and Pause AI (`home`; PAGES §4.6.1, §4.6.2; S11.4.a; O239)

On GraceUI 0.2.46's quick switches and live pages (D252, protocol 1.13) and 0.2.49's header switch (D256, protocol
1.15), from the model calls' record the DLL keeps (`SpaceFacts::calls`, en-proto's `CallsView`, `ai_calls()`) and Pause
AI as the core holds it (`SpaceFacts::ai_paused`, `ai_paused()`). AI › Requests, the record's own page until O239, is
gone: AI › Payloads (below) has each call, and over its list the session's figures:

- **`usage`**, published once a second: tiles (Calls, Tokens in, Tokens out, Failures, and Cost, only once a
  provider's reply reported one, D18, "for N calls"), the hour's line, calls for unasked lines and every request the
  client sent in the last hour against `budget.requests_per_hour`, which counts them all, with the cost's unit said
  after it when there is one, and `home`, Home's one line.
- **Home** (live): How it stands, one sentence, in which a pause leads at L2 when not dormant ("AI is paused for this
  session.", en-proto's kAiPausedStatus, and how to end it) and comes last otherwise; and, at the page's end, Model
  calls, one line from `usage`'s `home` member: how many calls this session, and whether any failed. Its header has
  Pause AI's switch (GraceUI 0.2.49's D256, PAGES §4.6.1's chip): the quick switch's command and state, `{ id = "pause",
  label = "Pause AI", command = "ai.pause", tone = "secondary", state = { topic = "status", field = "ai_paused" } }`,
  sent by GraceUI as `{"on": ...}` flipped from `status.ai_paused`, "Not known yet" until it comes.
- **Pause AI for this session** (D15): the space's quick switch (`[[space.quick]]`, GraceUI §78's form) and Home's
  header switch (§82's), `ai.pause`
  `{"on": bool}`, its state `status.ai_paused` (published from the first body, starting or not), living on Home. The
  command is answered at once and handed to the DLL as an `AiRequest` of kind Pause (`ai_pause()`, which the core takes
  in the same wake); an argument that is not a boolean `on` is `invalid_value`; its note's key says on or off. It is
  not sensitive: a paired device may pause and resume, as it may press Try every job. While paused, `selftest.run` and
  `models.list` are refused `not_now` in en-proto's words (kAiPausedSelfTest, kAiPausedModelList), the AI pages lead
  with the pause, and Payloads is greyed at L1 with the other AI pages.

## AI › Payloads (`ai.payloads`; PAGES §4.6.2; O183 to O187, O239; proposal 0007 §9; S13.2.k)

On GraceUI's table with a row's detail (0.2.149's `row_detail`) and its document block (D251), from the payloads the
DLL keeps beside the calls' record (`SpaceFacts::payloads`, en-proto's `PayloadsView`, en-shell's `Payloads`,
`ai_payloads()`), in both views, with no gate, no ribbon and no Developer views needed (O185 b, O186 a):

- **This session**: `usage`'s tiles and the hour's line (above).
- **The list** (`payloads`): a line per call the record keeps (20, or 200 with Developer views from the next start),
  newest first, keyed by the record's row id: Call (its purpose, its job a chip), Speaker as shown, Model (a model id
  shaped like a path left out, PV5; a model list's provider), First words, In all, Tokens, Ended and Time, a figure the
  record hasn't left out; filtered by Job and How it ended, sorted by time (newest first), In all, First words or Tokens
  on each row's hidden keys, no search (PV4); published at most twice a second.
- **A call** (`payload/<row>`, a family, private, GraceUI D274): published only while watched, when its call or the record changes,
  at most four times a second while a reply streams; a member's last body is dropped when it is unwatched. One section,
  Sent and received, holding one `document` block on the member, a document `{title, blocks}`:
  - **Sent** (a level-2 heading; "Sent · First request" and "Sent · Regeneration" for a call of two requests): for each
    attempt a "Settings" heading, the provider and how it went out in a line, and each field of the body as it carried
    it in a code block, one a line ("name: value", a string as itself and anything else as compact JSON); then each
    message under its place and role ("1. System"), its text in code blocks, line breaks kept.
  - **Received** (the same headings): "Answer", the whole answer as it came (its <think> sections, Recall line and all
    the speech pipeline removed) in code blocks; "Reasoning", what the provider sent beside it; then a list: the finish
    reason, the model that answered, the tokens, the times, how it ended (en-proto's error words and the HTTP status)
    and each attempt's end.
  - **What EldenNet made of it** (`made_blocks`, from the record; O239), last and only where there is something to say:
    the words that reached the screen when they are not the answer's own, and what the light check caught (O224), by what
    came of each and its keys' short ids, never a word.
  - A call whose payload was not kept (a model list's never is): a line that says so, its provider, its times and how it
    ended.
  - A call the record no longer keeps, or a key that names none: a document of one line, "This call is no longer
    kept." (`payload_gone()`; a document block has no empty words of its own), published once.
- **What is never in it** (PV2, PV5): a configured key's value (the DLL's `ai_mask_keys`, `[key]`), a base URL, a
  server's message or a header (none is in the facts), a model id shaped like a path (`[path]`, the keeper's), and, as
  it is published (`payload_scrubbed`), a word shaped like a path (`[path]`), a URL or a local address (`[address]`) and
  a SteamID64's shape (`[SteamID]`) in a message or an answer; a body field's value is masked of a SteamID's shape alone
  (a compact JSON's `\n` is no path). The Tarnished's name is never masked: a payload is seen whole (O183).
- **The size**: the keeper's bounds (64 KiB of a request's messages, 64 KiB of an answer and its reasoning, 8 KiB of an
  attempt's fields, four attempts, two requests a call), then GraceUI's caps on a document (its document.h, which the
  browser view's document.ts matches): 64 KiB of the member's published JSON, past which nothing of it is drawn; 400
  blocks; 16 KiB a code block, 2000 characters a paragraph, a note or a list item, 120 a heading, a block past its cap
  left out silently. So each text is split into code blocks of at most 15 KiB, at a line break in a block's second
  half where there is one, and the member is kept within 60 KiB: what was sent is cut first (a message or an
  attempt's settings, the longest first, down to 1 KiB), then the reasoning, then the answer, then the same again down
  to nothing, each at a character's start and each cut said in a note of its own ("N bytes of this message left out,
  to fit the page."). Only the page's view is cut: the keeper holds the whole of each.
- A reply's Recall line is in the whole answer. Related: AI › Models and servers, System › Traces, Tools › Workshop. Greyed at L1
  with the other AI pages.

## System › Performance and System › Traces (`system.performance`, `system.traces`; PAGES §4.6.7; S11.4.a)

Both live (D252), in System after Status (Status, Performance, Traces, Logs, as PAGES §4.2.1 has them), each on one
topic, with EldenNet's own figures alone: never one of GraceUI's or the game's as EldenNet's, and a figure with no
source in this version left out (absence is silent).

- **Performance** (`system.performance`, `SpaceFacts::perf`, en-proto's `PerfView`, which the DLL fills each wake from
  the reader's histograms on T2, its own of the core's steps on T6 and the core's log in memory): This session,
  `stat_tiles`, the core's steps' p99 and the reader's, each once it has run; Budgets, a `check_list` on the `budgets`
  member, C3's limits for the reader's step beside its figures (its mean within 0.15 ms, its p99 within 0.5 ms: passed
  within, a warning over); Tasks, a table on `tasks` (Task, Steps, Mean, p99, Longest), a row for the reader's every
  step, each reading it built and the core's every step, a kind that has not run left out; Storage, a key-value list on
  `storage`, in words: no database in this version, and the conversations' log in memory (its entries, at most 4,096,
  and those that gave way). A p99 is its histogram bucket's upper bound (up to a fifth high, never low); the mean and
  the longest are exact. No frame cost (EldenNet registers no callback on GraceUI's frame in this version: its panels
  are lists T6 submits, which GraceUI draws) and no memory (EldenNet counts none), so PAGES' tiles for them wait for a
  source; nor C3's other limits (the render feed, the panels, the callback, the frame rate). Related: Status, Traces.
- **Traces** (`system.traces`, on `traces`: `SpaceFacts::traces`, en-proto's `TracesView`, which en-core's calls'
  record keeps with its rows, `ai_traces()`): This session, `stat_tiles` (Half the lines show within; 9 in 10
  lines show within, from 10 lines shown on; Half the answers start within; Lines this session, "of N shown" when some
  calls for a line showed none) and a sentence that says what EldenNet aims for where Dialogue's model runs
  (C5's targets: a cloud provider's 1.6 s and 3.0 s, a local one's 2.5 s and 4.5 s) and whether it does; Lines, a
  table of each line's call kept, newest first (Time, Kind in PAGES' words, Job as Payloads shows it, Queue, First
  token, First page shown, Total, Verdict: quick within 1.6 s, acceptable within 3.0 s, slow beyond, a call-out's by
  1.5 s and 2.5 s, none for an unasked line or one with no page), a time it does not have left out. No text at
  all: no line, prompt, speaker, provider or model. Related: AI › Payloads, AI › Models and servers,
  Settings › Developer. Payloads names Traces among its Related now, and Status names Performance, as PAGES gives
  them.

## Tools › Workshop (`tools.workshop`; PAGES §4.6.8, SP8; S11.4.a; GraceUI D258)

EldenNet's raw workings for testers, SP1's one exception, increment 0.2, in the browser alone (`browser_only = true`:
absent in game, from its rail, search and Related), present only while Developer views are on (`shown_with =
"debug.panel"`), behind its gate once a page load, nothing of it drawn or watched before (`gate`), and under the red
Spoilers ribbon at its top (`ribbon`; SP8's ribbon read as the page's own, S11.2.bk). Its words are the owner's (O129
(a)): the gate's "Workshop shows EldenNet's raw workings: the text sent to the model and its replies, every event, and
what each character knows. It contains spoilers. Open it for this session?", its button "Open Workshop", its
description, help and section titles. Live (D252). Its header switch, Record this session (D256), sends
`recording.set` {on}, sensitive (D221: it writes to this PC's disk, as `debug.record_sessions` does; O131 (b)). Its
facts are en-proto's `WorkshopView` (`workshop.hpp` there), which the DLL keeps on T6 while the switch is on, null while
it is off; `Workshop` (`workshop.hpp`) builds the bodies, keeps the events stream and takes the command:

- **The last prompt and reply** (`workshop.exchange`, members `facts` and `parts`): the newest call of a conversation
  or of the profile editor (O-g (a)), as sent and as answered: its job, purpose, provider, model and the model that
  answered, its outcome in en-proto's words, finish reason, times, tokens and attempts, what was asked for (the length,
  the temperature, the stop sequences, a schema), and the bytes left out past its bounds (64 KiB of messages, 16 KiB of
  reply and of raw text); then a `report_preview` part a message (its role, and the cache mark after it) and one for
  the reply (its text, and the content as the model wrote it, its reasoning included, where it differs), each a `code`
  field. The DLL has replaced each configured key's value, anything shaped like a key and the playthrough's name
  (matched whole: "[the Tarnished's name]", PV2) before it kept them; here the words shaped like a path or a local
  address and a SteamID64's shape are scrubbed again (`words_scrubbed`, the bug report's rule, PV5). A server's
  message is never kept: the outcome names the error class and its HTTP status.
- **Every event** (`workshop.events`, a stream, ring 500): each of Augur's events of every step, unfiltered, in the
  golden files' form (en-augur's `event_json`), the game's handles named h1, h2, ... for the session; a filter bar on
  kind, class and source and a search in the line (D257); and `workshop.status`'s `events`: how many came, how many
  are kept, and the bus's drops this session.
- **World view** (`workshop.world`, members `frame`, `stages`, `flags`, `tracks`): whether the playthrough's flag frame
  is read, the journey, the watch list, the region; each world stage T, U or F with its `when`; each catalogue flag's
  id, block, whether it is watched, its bit, whether its id exists, whether it is verified in the file and here, what
  it reads, its kind, NG+ rule and spoiler level (a filter on what it reads and on verified here, a search on its
  alias); each track's active step.
- **What each character knows** (`workshop.known`): each persona's known set at its active stage, an item a row, its
  certainty, path, own affairs and whether block 5b shows it or offers it (a filter by character). The reaction cue
  that would fire now comes with memories (v0.3): absent until then (O-c (a)).
- **Unknown characters** (`workshop.unknown`, members `rows`, `toml`): those of the snapshots that bind no persona, by
  NpcParam row and entity id (64 kept, the least recently seen going), with their model, type, team, snapshots, first
  and last seen and nearest distance; and a `report_preview` part each with its `[[persona]]` row for
  identity/personas.toml (ids and numbers only, never a name), a `code` field to select by hand; and Copy alone on the
  block (GraceUI 0.2.56's `share = { copy = true }`, D263): the body's `share` holds every row's TOML, a blank line
  between, LF line ends, 256 KiB at most, as `eldennet-unknown-characters.txt` (the name D263's share holds; no Save is
  offered). GraceUI copies on the click alone and sends EldenNet nothing; a device never gets the share.
- **Recording** (`workshop.status`'s `recording_on` and `recording`): on or off and why, the file this session, its
  lines and size, the rotation, the folder named in words, never its path; and a shortcut to `debug.record_sessions`
  (homed on Settings › Developer: a browser-only page is no setting's home).
- **Event kinds** (`workshop.kinds`, members `kinds`, `rules`): each of Augur's 50 kinds, its builder or what it waits
  for, its placeholders, its payload's fields as the golden form writes them (en-augur's `kind_fields`), the rules
  loaded for it; and each rule loaded, its signal, detector, class, radius, key, times and file and line.

While Developer views are off the space publishes nothing on these topics and takes no event; `recording.set` is
refused `not_now` with "Turn on Developer views in Settings › Developer first."; and the moment they go off each watched
state topic gets `{}` once and the stream an empty batch past a gap (protocol 1.1), since GraceUI's server holds a
watched topic's newest body and a stream's rows for later watchers (G-5's answer: as planned). Every body stays within
`kWorkshopBodyMax` (240 KiB): a table's rows past it are left out and counted. Every `workshop.*` topic is drawn on
Workshop alone, and no setting is homed there. **Workshop is on this PC alone, by pc_only (GraceUI 0.2.57)**: the page
and each `workshop.*` topic say `pc_only = true` (D264, protocol 1.20; the owner's O132 (a)), so GraceUI's server leaves
the page out of a paired device's page data and refuses a device's watch of a Workshop topic with not_now, "Only on the
PC the game runs on.", and `recording.set`, named on Workshop alone, stays sensitive.

## First light, the first-run setup (`setup.hpp`, page `setup`; PAGES §4.6.10; S15.1.a; GraceUI D278)

A flow page outside the rail, its six tabs its steps, which GraceUI draws in both views with Back, Skip, Next and
Done: the launcher's four notices, whether this game is ready (one line, or its problems alone: `wizard`'s member
`game`), where the models run, who does what with its try-out, combat lines, and what is ready with how to talk, which
names the talk key as GraceUI binds it, and the pad's way beside it where it has one. Each step
shows what the pages show, by their own topics and commands, and settings as shortcuts: it homes nothing.

- **`Setup`** is the state machine, without the game: the space gives it `SetupFacts` (whether conversations' provider
  may answer, the newest try-out, how EldenNet stands), answers `wizard.step` {step, go} from it and publishes
  `wizard` {step, done, blocked, start, sentence, checks, game}. A press for a step that is not the one shown is a `conflict`,
  so one press never moves twice. Where models run, Who does what and combat lines wait, in words, for what
  they ask, and may be skipped; a skipped step is not checked.
- **It asks to be shown once**, on a first run: no `setup.done` in settings.toml and no provider that may answer,
  judged once a session when the providers' file has been read, never under the banner nor while settings.toml is
  refused. `take_setup_invite` is true that one time, and the DLL posts `setup_invite` as a notice at the title or in
  the world, for 20 s, naming the menu's key as GraceUI has it (F5 in words where GraceUI does not say, D393): GraceUI
  opens nothing by itself, and lands the menu's next opening on the flow.
- **Done** is a change, `setup.done`, which the DLL writes to settings.toml with the session's others. Run setup again
  (Settings › General, `wizard.restart`) goes back to the first step and clears no choice.

## The journey's pictures (`pictures.hpp`, `overlay.hpp`; S14.3.e; WHY§1129; GraceUI D369)

A picture of the game's whole frame for each step of the Journey's chains, kept by GraceUI under
`Game\GraceUI\user\pictures\eldennet\` and never by EldenNet. `Pictures` holds the rules, portable and pure: a stored
event (a `db::Append` the core sends) asks a capture when the Journey draws it (`moment_of`: a talk ended, a fight
beside, a death seen, a great foe felled), while it is fresh (its play time within 3 s of the newest snapshot's: an
event held while the file opened would stand for a later frame), and while its journey holds fewer pictures than
`journey.pictures` (10 to 2000, 300 by default; Settings › Interface). The count is the store's
(`JourneyRow::pictures`, as the memory pages last read it) with the captures waiting and those taken since; at the limit
the journey takes no more, and a journey whose count is unread asks nothing. Keys are `j<journey>.s<event>`.
`Overlay::capture` asks GraceUI for the whole frame (no NPC's box on the screen yet, so no crop), `forget_pictures`
deletes a journey's by its prefix `j<journey>.`, and `Step::captured` gives each capture's end. Only where GraceUI
offers them (0.2.136's "pictures" cap and the table's two slots) and step polls (never for a connection of notices
alone). GraceUI's Pictures switch for each mod, on its Installed mods page, is the one way to turn them off (a capture
then ends `off`), so the page names it.

In the DLL (`win/overlay.cpp`'s `overlay_pictures`, T6 after each step of the core): a capture asked for each such
moment, dropped on any answer but ok (busy included: GraceUI keeps three waiting, and a retry would capture a later
frame, GR31a); a journey's forget (the core's `db::Forget` with no persona) deletes its pictures; an NPC's forget and a
rollback leave theirs to the journey's, since one key may be another's prefix. A picture taken goes to the core as
`CoreInput::Picture`, which alone writes the store's record (`db::PutPicture`: the moment and the picture's size, no
pixels and no path). The log holds counts and statuses alone, never a key.

A step shows its picture from GraceUI 0.2.137 (D370, D371, protocol 1.31, the floor then): `MomentFacts::pictured` is
set from the store's recorded pictures (`PageRows::pictured`, read with the graph's moments), and a step's node names
the key of its first moment with one as its `image`, so only a capture that ended ok is named. The browser on this PC
draws it as the node's face and in the step's row; the game's menu, the newest 210 at the page's opening.

Quest steps (S14.3.d; O213; WHY§1136): `moment_of` keeps each meeting's stage as the event recorded it (a talk is a
meeting when its committed lines less the Tarnished's are at least one; a `NativeTalkEnded`, a moment of kind `Native`,
always is), and `add_quest_steps` puts a `Stage` moment before the first meeting at each person's stage whose Journey
line the content gives (the persona's `journey` and `journey_title`, looked up by the DLL), with that meeting's
picture, then drops the native talks. Its node is `q/<event>` of the `quest` kind, its details `<journey>.q.<event>`:
its card with its line. It ends a run of talks. A base stage's moment (`base`) is no step: its line is the person's
card's First meeting, and its meeting keeps its picture (WHY§1123). A native talk never asks a capture.

Sightings, stage changes and the fell line (K72; WHY§1138): a `PersonaSeen` of a persona is a moment of kind `Seen`
and a `StageChanged` one of kind `Changed` (its `to` and `from`), both dropped once read. A stage with `journey_on =
"seen"` stands at the first sighting while current, or a meeting if one comes first; one with `journey_on = "event"`
at the first change into it. A `Fell` moment takes the `journey_fell` line of the stage its death recorded or, when
that has none and the stage moved into it within `kFellWindowMs` (10 s) before, of the stage it moved from; the line
is the last item of the fell step's card. `Pictures::want` asks a capture for a sighting or a change only when the
DLL's `StageLines` give its stage a step that stands there, once a session for each (`tried`).

## Tests

`en_overlay_tests` (doctest): in every build, the Characters pages (`test_characters.cpp`: the page data with its
master, families, editor and marks, the bodies from invented characters, every refusal at the entry point, the
requests handed over with their reply handles, the answers later, what is published when, and the spoiler golden: no
string a projection does not publish reaches a body), the surfaces laid out (the panels' places, text decoded, upper-cased
and wrapped, a page's, a card's, the box's and the hint's lists checked as GraceUI checks them, the caret and its
scroll, the fades and PageShown, the toasts' keys, the input mapping and the swallowed character, the type at connect
by Plain text and its cap, each type's faces and the name line in its own face), the feed and the labels
(`test_barks.cpp`: the distance steps and their hysteresis, the projection, the edge, the label's wrap, BarkShown on the
first frame, the feed's three lines and 4 s, a label's place, step, hold and no name, the wait for a head, the chevron
and the drops, at most two labels, a page over them, a line let go of, the persistence and the despawn, the smoothing
and the overlaps, the content scale, and no allocation in a frame after warm-up, counted by the program's own operator
new, `tests/alloc_count.cpp`), the view's lines (every section, the
newest event and the newest change
first with their ages, each event's columns and its square's source, full lists within the view's lines and its panel,
nothing but our words and numbers whatever the status holds, a long word cut), the newest ring (the last N, the newest
last in its copy, every push counted), the world-state claims, and the space:
its generated page data (the ids, the rail, the increment, GraceUI 0.2.5's checks met), settings.set and settings.reset
with each refusal, a secret's status alone, the AI pages' topics, commands, preset and keys (a key in no frame, answer
or note), what is published and when, the logs stream's batches and ring, the words
(no lamp while starting, the banner's own, absence silent, nothing personal), Content packs' topic from invented content
(`tests/content_fixture.hpp`: each section's member, a layer refused alone and a reload refused at a line, a card turned
off, no count of nothing, and no path that is not relative to the folder, PV5), Docs (its master page and search, the
eleven documents in PAGES' order, each within GraceUI's limits, its links to documents and headings that exist and no
address, About's slots filled or their rows left out, the list and the documents published once and About again when a
slot changes), Bug report (its form and preview, the parts in plain data, the player's words leading the preview and in
no other topic, answer, note or log row, scrubbed, refused in words over 2000 characters or with a control character,
cleared by an empty field, the optional parts' switches and an always part's refusal, the log's newest 30 lines
scrubbed again, settings without a secret or a path), Requests and Home's line (`tests/calls_fixture.hpp`: PAGES'
columns and words, the sort keys left out where a call has none, the tiles, the hour's line and Home's,
cost only where reported, nothing without a record, no address, key or path in a frame, a model id shaped like a path
left out, the body within the frame to a page with the newest text kept), Pause AI (its command handed over, refused
without a boolean, `status.ai_paused` and Home's sentence, the leads, the self-test and the model list refused
in en-proto's words), Performance and Traces (`tests/system_fixture.hpp`: the tiles, C3's limits beside the figures with
a warning over one, the tasks and the storage in words, a kind of step not yet run left out, no frame or memory figure;
the traces' tiles and sentence against the cloud and the local targets, the 90th percentile only from 10 lines, the
table in PAGES' columns, a time not known left out; nothing published without facts, the rates, and no text, address,
path or SteamID in any frame of either), and in the Linux builds the five fixture states'
`tests/pages/<state>/topics.json` (EN_UPDATE_FIXTURES=1 writes them anew). In the
Windows builds, under Wine, the connection against a fake GraceUI of our own (`tests/fake_grace.hpp`; graceui-sys has no
C mock): ABI 1.17's table, answering as GraceUI 0.2.126 answers and checking as it checks (connect's answers, notices
under keys with their UTF-8 text, durations and the inactive answer, the registration window, hidden panels and their
moves in place, hotkeys, request_input's rules with one holder and its holder mail, unread events discarded at its end
and its end before the next holder's, poll's events in GraceUI's order and by the event's size, each struct read and
written as far as its size, the space's slots and their wake, answers within their deadlines, every slot inactive once
the overlay turns itself off, and submit's draw-list checks: counts, bounds, ranges, indices, clip rectangles inside
the panel, known textures, the stride). The cases: the space registered once for its views, or not without the cap or beside anti-cheat; watched
topics published, each command answered once, nothing while unwatched; a frame too large kept; poll passing over the
display's event and any later kind; connect's request; each
failed connect headless; the banner replaced in place and withdrawn, the badge, a long text cut (on a character's
start), a note's duration, a full answer not kept; an answer past its deadline refused, the draft's slow one kept; the
view's and the Mark's hotkeys rebound; the fake's sized structs and a hidden panel's input not now; GraceUI's log at connect (behind the cap, not in the notice-only mode) and its refusals once a minute; the
notice-only mode;
the world-state claims sent on change, and none without the cap; the view (its atlas before any submit, a hidden panel,
F11, a list before it shows, lists every step while open, hidden again, an even count of presses leaving it as it
was); a view that cannot be made; the surfaces (`test_chat.cpp`: what connect registers, faces too late after warm-up,
Plain text's faces at connect and only their files read, the serif without the cap or with Plain text off, a change of
Plain text in the session noted and nothing registered, older GraceUIs without the chord or the holder's events, the
box opened with its input, typing with the swallowed
character, the caret, Enter, the line's limit and a kept draft, Esc, danger, focus lost and the model's Shut keeping
the draft, refused and not now, a page's PageShown and its fade at ten frames a second, Tab, toasts (one answered
full posted again), the hint's key
words and their change, a fault, the wait handle, one set of panels moved in place over forty displays and a new set
per display without the cap, the rollback choice granted, answered and closed by danger, each holder's events in the
window before a poll, GraceUI inactive while the box or the choice holds, a holder's unread events discarded, and the
own-initiative lines' panel: BarkShown on the first frame, the
feed's line without a render feed and a label with one, a late line dropped, the panel hidden once none is left); the
Mark's hotkey and its presses; F11 or Pause taken by another mod, registered
unbound with its id; GraceUI gone.

CTest also runs `en_pages_build` (`tools/pages/build.py --check`), `en_pages_lint` (GraceUI's own page lint, from a
GraceUI checkout whose files match the pin, `EN_GRACEUI_SOURCE`) and, in a Linux build with `EN_GRACE_DEV`,
`en_pages_preview`: grace-dev serves each fixture state, a browser of our own (`tests/pages/browser.py`) reads every
topic back and sends commands, and each page's in-game structure (`--dump`) matches `tests/pages/golden/`
(EN_UPDATE_GOLDENS=1 writes them anew), but Tools › Workshop's, whose dump is refused in every state (it is in the
browser alone). With `EN_GRACEUI_SOURCE` and its `web/` built, `en_pages_browser` runs GraceUI's space check (D265) on
two folders of the world state, Developer views off and on, in GraceUI's real browser view: no console error, CSP
violation, off-origin request or text under 4.5:1, and each view's rail, each page's presence and the text of Home,
the AI pages, Tools › Workshop and Settings › Developer as `tests/pages/browser/` holds them (Workshop behind its gate
in the owner's words, under its ribbon, absent with Developer views off and on a paired device; Home's and AI's held
since GraceUI 0.2.62 reads a page once its every topic has come, D269); skipped while `web/` is not built. Workshop's
own cases (`test_workshop.cpp`): its four page fields in the owner's words and its place,
every `workshop.*` topic drawn there alone and no setting homed there, nothing published, kept or taken while
Developer views are off, `{}` and the stream cleared the moment they go off and the bodies back when they come on, the
stream's ring and batches, the bodies from invented facts with the prompt's paths, addresses and a SteamID's shape
scrubbed, recording.set at its one command path, and every body within the frame at the facts' bounds; the world
state's `topics.json` holds Workshop's topics with Developer views on.

End to end, the fake game's harness runs eldennet.dll with a test build of GraceUI under Wine with Direct3D 12
(`tests/fakegame/README.md`), `launcher-eldennet-graceui-pages` among its cases: F5's menu on EldenNet's pages, a
setting changed from it, and a browser on GraceUI's server reading the topics and sending commands; and
`launcher-eldennet-graceui-events`: the fake game's world and the lifecycle raising Augur's events, and the view's
squares of both colours counted on the game's frame; `launcher-eldennet-graceui-workshop`: Workshop's page data,
its topics while Developer views are on, Record this session off and on, Workshop never drawn in game, and its topics
cleared once the switch is off; and `launcher-eldennet-graceui-talk-workshop`: the first conversation's request and
reply on Workshop, the character's name masked in the line typed.
