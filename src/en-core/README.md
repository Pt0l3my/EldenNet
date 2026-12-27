# en-core: the engine's core

The core of EldenNet's engine (ARCH §2.2), C++20, MIT: it steps on the inputs the shell drains (snapshots, lifecycle
messages, T1's banner, the tick) and answers what the shell does and what the player sees. Pure (ARCH §2.3): no I/O, no
threads, no clocks and no Win32; time is the snapshots' own `mono_ms` and the `now` the shell passes. Its static
library `en_core` is a module the DLL links (`en_dll_module`).

## The v0.1 slice (the first in-game build, part 5)

What it holds is the slice the spikes need (the lifecycle without the store, the offline and multiplayer gate, the
ladder with Dormant) and, since the first conversation (WHY§364), content, identity and the conversation, below. Barks,
memory and the store come later.

- **The gate** (`gate.hpp`, ARCH §5.1, DESIGN §3.4). `judge(snapshot, session_failed)` is the predicate: `session` Ok,
  no anti-cheat, no co-op mod, and a solo world of one's own (Host, one's own world, no lobby, one entry in the player
  set) when the main player is there, else a quiet title (the title screen, no lobby). At the title an untested
  `session` is no failure where the table lacks the lobby's state: what tests it is made when a save is loaded, and a
  world is never clean before it has passed. The first clause that fails is
  the verdict's reason (`Unclean`: `gap`, `session_failed`, `anticheat`, `coop_mod`, `not_solo`, `lobby`, `loading`).
  The role, one's own world and the lobby are asked for only where the game's table carries them
  (`Session::carries_…`); a co-op mod's module is never clean (DECISIONS O230). A value the table carries and that was
  not read is never clean: `Unknown` is never Host, None or Title, and a `gap` snapshot is not clean. `Gate` adds the
  hysteresis: closed at first; closed on the first snapshot that is not clean (C4: within one snapshot period); open
  once every processed snapshot has been clean for 5,000 ms of mono time with no gap between two of them longer than
  1,000 ms (a clock that goes back starts the hold again too). A `session` group that failed or tripped, seen in a
  snapshot's health or by its GroupTripped message, keeps the gate closed for the rest of the session. Snapshots that
  stop coming close it after 5,000 ms, by the tick, as a gap does: what happens in the game meanwhile is not known
  (WHY§1820).
- **The lifecycle** (`core.hpp`, ARCH §9). Phases `gate`, `banner`, `ready`, `title`, `playthrough`, `in_world` and
  `loading`, Dormant being the gate's orthogonal region:
  - DataReady → Ready and L2; T1's banner (`BootBanner`: unknown build, anti-cheat, not started, discovery failed,
    registration faulted, inert) → Banner and L1, for good.
  - Ready → Title at a quiet title screen, → Loading during a loading screen (a load then), → the world when the main
    player is already there (a very late load).
  - Title (or Ready, or Loading with no playthrough yet) → Playthrough → InWorld when the snapshot shows the main
    player in game with the structural groups' phase B passed, a PlaythroughReady has named the character (slot 0–9,
    the same slot as the snapshot's, a name), and the play time has risen since the previous snapshot. Without the
    store there is no database to open, so InWorld follows on the same step; with it, the store's `Opened` will.
  - InWorld → Loading when the main player is gone, the load counter moved or the screen is not InGame; → Title at the
    title screen (the playthrough ends; the same character again is a new playthrough).
  - Loading → InWorld once two consecutive snapshots show the world with the same load counter (or none) and the same
    character: the identity of a newer PlaythroughReady, or, without one, the same slot and class; another character
    → Playthrough.
  - What C2 would have said is rebuilt from the snapshots when its message was lost (ARCH §1.3): structural groups Ok in
    the Gate phase stand for DataReady (the capabilities from their health), and a structural group Tripped in a
    snapshot's health for its GroupTripped.
- **The ladder** (ARCH §6.8): `starting` until T1 has reached Ready or stopped, then L2, or L1 once a banner is up: T1's,
  a structural group tripped (`task_tripped`, or `session_failed` for `session`) or anti-cheat seen later (the banner
  stays and the gate stays closed). L1 is for the session. From L2, the model client's health (`proto::NetHealth`,
  which the shell passes when it changes) takes it to L4 with a healthy dialogue model, or L3 once an optional group
  has tripped (in a snapshot's health or by its GroupTripped) or a part of the core is off after faults (below), and
  back to L2 when the model is not healthy. "AI
  paused" waits for its setting. `ai_allowed` (C15) is the gate open at L2 or above; speech needs L3 or above.
- **An exception stays in its part** (ARCH R8; `core.hpp`'s `Part`, `Core::contain`): the conversation, what is said
  unasked, the memory jobs and the bark pools' job each run inside a handler. A part's first exception lets go of what
  it was doing (the conversation ends as after a fault of the box's, its calls cancelled and its lines kept; a memory
  being written is put off, its job's `last_error` `internal`), and the second turns the part off for the session, with
  a toast and a line of `part_troubles()` for the pages; the pools', which nobody sees, says it on its card alone. The
  step's `faults` name each by its class (`fault_word()`, such as `json.302`), never by its message, which can quote what
  was read. An exception anywhere else leaves `step()`: the core is then over, and whoever runs it puts a new one in its
  place for the `core_fault` banner alone.
- **What the player sees** (ARCH §5.4, §10.3): `banner_text(reason, build, detail)` gives the banner's words, and the
  badge "EldenNet paused (multiplayer)" is up while in a world with the gate closed for a reason of the session, until
  the gate has held its 5 s again. A loading screen closes the gate too (it is neither a world nor the title), but
  raises no badge: the badge is for another player, another world or a lobby (impl).

- **Augur** (part 11; en-augur, ARCH §8). The core links en-augur and runs it on every step, before anything that
  consumes events: the slice judges the input first, and the step's lifecycle changes (DataReady, PlaythroughReady,
  loading started and ended, the title, the gate, the ladder, and each read group's trip, once per group) are Augur's
  Lifecycle facts on the same step. `AugurView` is what en-core supplies Augur: the Tarnished classifies as Player, a
  character bound to a loaded persona (identity.hpp) as that persona at the stage the knowledge's view gives it, and
  since v0.4 a card as its card and variant and everyone else as Mute (who.hpp, below); a persona perceives while it is
  conscious at its stage and the stage does not mute it (v0.3; MEM §1.2), Augur checking it is alive; `rng` is
  splitmix64's finaliser over the seed root (0 until the store). Since v0.3 the conversation's commits are events too
  (`speech_events`): ConversationStarted (T), PlayerSaid and NpcSaid (P, at a reply's first page; later pages grow it),
  ConversationEnded (P, the persona only), each with its audience resolved and frozen by Augur and dispatched after
  Augur's own (`Outputs::events`). `world_facts()` gives the game's meanings (teams.toml's hostile set {6, 7, 27, 29, 48},
  the victory banners 1 to 4 and 22, the throw states 3 and 4 of a critical hit, the open world's areas 60 and 61), each
  to verify in its spike. The shipped rule files, `content/eldenring/augur/*.toml`, are built in at configure time
  (`builtin_rule_files()`: v0.1 has no content loader); `load_rules` replaces them, keeping the old set on any error.
  `Outputs::events` holds the step's events in dispatch order (no subsystem subscribes yet).
- **Predicates** (`predicates.hpp`, DESIGN §10.4): the DSL as v0.1 evaluates it for Augur's `requires`: `true`,
  `false`, `!`, `&&`, `||`, parentheses and comparisons of `runes_held` (the runes held) and `journey` (ng_lvl);
  `world()` and `knows()` refused in Augur, and `flag()`, `boss()`, `stage()` and `region()`, which v0.1's predicates
  do not read; at most 1 KB and 32 deep; an error is a fixed text with its column, never a quote. `runes >= n` has one
  meaning everywhere, MEM §6.6's, the great runes through the catalogue's `runes.ge<n>` aliases (WHY§474): v0.1's
  predicates refuse it as they refuse `flag()`, so a persona's `when` on it is Unknown in the directory, and the
  knowledge's predicates (below) evaluate it.

`Core::step(CoreInput, Mono)` takes one input (`unique_ptr<WorldSnapshot>`, `Lifecycle`, `BootBanner` or `Tick`, and
since the first conversation a `proto::UiEvent`, a `proto::LlmEvent` or a `proto::NetHealth`, below) and answers
`Outputs`: the game commands (one `SetTracked{}` when the gate closes or a world is left, ARCH §5.2, §9),
`ai_allowed` for C15 (the gate open and L2: at the title it allows the wizard's and the self-test's calls, never
speech), the `State` (phase, level, gate and its reason, Dormant, badge, banner, counts) and the step's `Change`s
(phase, gate opened or closed with its reason, level, banner, badge) for the log, the recording and the status block,
and, for the first conversation, `ui` (the `proto::UiModel` the surfaces show, C6), `requests` (the `LlmRequest`s to
submit, C9; none while `ai_allowed` is false, C4), `cancels` (the request ids to cancel), `commits` (the step's, already
in the core's event log) and `ended` (a conversation ended on the step).
The player's character's name stays inside the core, in the playthrough's identity; nothing here writes it.

```cpp
#include "en/core/core.hpp"

en::core::Core core;
auto out = core.step(en::core::CoreInput{std::make_unique<en::proto::WorldSnapshot>(snapshot)}, now_ms);
if (!out.ai_allowed) net.set_gate_open(false);           // C15
for (auto& c : out.game) commands.try_push(std::move(c));  // C4
```

## The first conversation: the interfaces (part 0, WHY§364)

v0.2's talk with one NPC is built in four parts: part 0, these interfaces; then part A (speech and the prompt) and part
B (the conversation and the eval) at once, each against the other's interfaces and stubs; then part C (the surfaces in
the DLL). A reply's path, in NPC §8.2's order, and who owns each step:

```text
UiEvent Submit    ─► Conversation (B) ─► PromptRenderer (A) ─► dialogue_request() ─► Outputs::requests ─► en-llm
LlmEvent Delta    ─► Conversation (B) ─► SentenceStream (A) ─► ReplyLint (A) ─► ReplyPager (A)
                     Conversation (B) ◄─ Sealing: a page, when the conversation needs one
                     Conversation (B) ─► Outputs::ui (its PageView) ─► the surfaces (C)
UiEvent PageShown ─► Conversation (B): commit on display
```

- **en-proto's `ui.hpp`** (part 0, then C's to read and send): `UiModel`, what the surfaces show after a step, and
  `UiEvent`, what they send back, with JSON forms carrying a version (en-proto's README). `ChatRequest::stop` carries
  the stop sequences, which en-llm sends as `stop` in a full body; `NetHealth` is the model client's health.
- **`core.hpp`** (part 0, then B's): `CoreInput` takes the three new kinds; `Outputs` gains `ui`, `requests` and
  `cancels`. Until B wires the conversation in, `core.cpp` takes each new input as a tick, so v0.1's behaviour and its
  tests are unchanged (`test_inputs.cpp`).
- **`speech.hpp`** (A's): three factories, each opening one object per reply that holds its state:
  - `Sanitizer` opens a `SentenceStream`: deltas in, `Sentence`s out (NPC §8.2 steps 0 to 7), each with what was
    removed and why (`Removal`: the reason and its bytes, never the text), the stream's `Flow` (more, the intent only,
    or stop and cancel), `withdraw()` for en-llm's Reset and the trailer's `intent()`;
  - `Lint` opens a `ReplyLint` from a `LintContext` (the regeneration flag, the safety level, the register, openers,
    tics, the names this turn shows, the told name and the last reply's `LintTally`): each sentence in, a `LintVerdict`
    out (pass, drop, regenerate with the hard list that hit, deflect, or stop at the previous sentence; §8.3, §8.4), and
    the reply's tally after;
  - `Pager` opens a `ReplyPager` from the persona's word cap: sentences in (`Take`: kept, the reply full, or over its
    caps, §8.5), and pages out when the conversation needs one (`Sealing`: a page with its hold and whether it is the
    last, a wait with page 1's fill deadline, or done; §8.6).
- **`prompt.hpp`** (A's): `PromptRenderer::render(DialogueContext)` gives the messages with their cache marks and the
  token estimate, or a `PromptError` (no record, a template's failure, over the hard cap); a failed render sends
  nothing (NPC §7.1). The context holds the persona's record as the content pack holds it (JSON, its stage resolved),
  the name as the game shows it, history, the scene (block 9), the recap and the reminder's list. `kDialogueStops` and
  `dialogue_request()` make the request NPC §7.3 asks for.
- **`conversation.hpp`** (B's): `Conversation`, the state machine of NPC §6.1 as a pure object, holding the parts as
  `SpeechParts` (references) and stepped with `ConversationInput` (the time, what the core knows of the world, and the
  step's surface or model event), answering `ConversationOutput` (the UI model, requests, cancels and whether it
  ended). Part 0's stub never opens.
- **`stubs.hpp`** (part 0; each interface's owner keeps its stub working): `StubSanitizer` (sentences at `.`, `!`,
  `?`), `StubLint` (passes all but a marker word, with §8.4's three actions for it), `StubPager` (a page per sentence,
  2 s, three sentences at most), `StubPrompt` (a frame and the recap, or the refusal it is told) and `StubSpeech`, the
  four as `SpeechParts`.

**Who owns which file.** Part A: `speech.hpp`, `prompt.hpp`, `src/speech/`, `src/prompt/`, `tests/speech/` and
`tests/prompt/` here, and `content/eldenring/{prompts,lexicon}/`, the repository's `tests/fixtures/` (but its
`flagstates/`), en-tools' `render_prompt.cpp` and `golden.cpp`, and `fuzz/`. Part B: `conversation.hpp`, `core.hpp`,
`core.cpp`, `src/content/`, `src/identity/`, `src/conversation/` and `tests/conversation/` here, and en-tools' `eval`
and `mockllm`, `content/eldenring/{identity,personas}/`, and the repository's `tests/scenarios/talk/`,
`tests/knowledge/` and `tests/fixtures/flagstates/`. `stubs.hpp`, this README's part 0 section and en-core's
`CMakeLists.txt` are shared: its globs take every `.cpp` under `src/` and `tests/`, so a new file needs no edit, and en-prompt is linked
already. A context struct of `speech.hpp` or `prompt.hpp` may gain a field with a default that changes nothing; a
signature, an enum's meaning or a stub's behaviour changes only by agreement between A and B. Part C reads `Outputs`
(`ui`, `requests`, `cancels`) in the DLL and sends `UiEvent`s, LLM events and `NetHealth` in; it changes `ui.hpp` only
by agreement, with its JSON version raised when a form changes.

**What A fills in:** the sanitizer's steps 0 to 7 (NFC, the 4 KB cap, reasoning tags, the trailer, the run-on, markup,
the frame, the whitelist, the splitter's boundaries), the hard and soft lists with their data files, the caps, the
splitter and the lazy pager with the hold formula, and the renderer over en-prompt's `MemorySource` with blocks 1 to
11, their caps and the trim order. **What B fills in:** the conversation's states and timers, the target order and the
gates (`conversable`, `safe_context`, the native-talk observer's fail-closed rule), queue-don't-cancel, the endings,
the draft kept per target, toasts, commit on display into a RAM event log behind the store's interface (WHY§364 (7)),
L3 and L4 from `NetHealth`, the core's wiring (`core.hpp`, `core.cpp`) and the eval.


## The first conversation: part B (WHY§364)

Content, identity, the conversation and the core's wiring; the eval is en-tools' (its README, "eval and mockllm").

- **Content** (`content.hpp`, `src/content/`; NPC §2.1, §3.1, §3.2; DESIGN §11.4). `load_content(files)` reads the
  persona index (`identity/personas.toml`) and each enabled row's record (`personas/<id>.toml`) from the files the
  shell hands over: the shipped pack's, then the overrides folder's, each of which replaces the shipped file of its
  path whole. Every file passes en-proto's `unsafe_for_toml` first (so a record has no multi-line string), its cap
  (64 KB, a persona's 24 KB, a character's 16 KB) and a schema of ours written from NPC §3.1's table: unknown keys, types, the closed values,
  counts and caps in words and characters, the base stage's `when = "true"` with its `road`, `at` and `state`, the
  four keys proposal 0006 moved to the knowledge file (`[knowledge]`, `[[awareness.tie]]`, a stage's `knows` and
  `unlock`) refused with where their content went, `beckon` with `beckon_src`, a `ci:` source only on a test
  persona, ids unique, a param row or an entity id bound to one persona, the record's id its row's. An error names the file, the line and the key in fixed
  words and never quotes a value; at most 64, then a count. The record is kept as JSON (`Persona::record`) beside the
  fields the conversation and the lint act on; `Persona::resolved(stage)` is what part A's renderer takes
  (`DialogueContext::record`): exactly the fields it reads (prompt.hpp's `kRecordFields`), as the file holds them,
  with `stage` the active stage, its `road`, `at` and `hears` inherited; nothing else is kept, so what is
  never rendered (the stages' `forbid`, `when`, gate fields and `beckon*`, the id, `seed` and `deflections`, knowledge
  and awareness) never reaches it. Files outside `identity/` and `personas/` are kept as they are, the overrides
  applied (`ContentPack::others`), for part A's prompts and lexicons (`speech_content.hpp`, below). The shipped index and records are built in (`builtin_content()`, as the rule files are); v0.2
  ships the pilot, Kalé (NPC §3.4; below), and the test persona `lantern_keeper` (NPC §3.5, `test_only`), and v0.5
  five unbound drafts with no row yet (Boc, Alexander, Blaidd, Patches and Varré; S14.1.b); a shipped
  persona that is no test persona records its provenance, `drafted` and `review` (PL12). The overrides folder's
  `disable.toml` (ARCH §11.6, DESIGN §11.4; S11.3.g) turns personas of the index off by id: their rows read as not
  enabled, so no record is read for them and the index, the directory and the knowledge are built without them
  (`ContentPack::disabled_personas`); its schema is checked as any content's (an unknown key or a wrong type refuses the
  pack), and an id that names nothing is a warning (`ContentPack::warnings`, then `Core::content_warnings()`), never an
  error, by its list and place, never the id: every card's, since v0.2 ships no cards, and one for each of
  `characters`, `kb`, `triggers` and `rules`, which v0.2 does not act on yet. Not yet: the seed's combat keys
  (NPC §9.11) and the alias table's use (§2.4).
- **The content made again while the game runs** (`content_again.hpp`, `src/content/again.cpp`; NPC §4.7, ARCH §11.6).
  `LastLoaded` keeps, for each of the player's own files (a layer, a character of their own, their words on themselves),
  the text that loaded last; `make` builds the parts from a new read of the folder with that text in the place of a file
  refused as it stands, and names the file in `held`. Any other bad file refuses the parts whole. It touches no core, so
  that the shell makes them away from the core's thread and `Core::take_content` takes them between steps.
- **Content packs' projection** (`content_view.hpp`, `src/content/view.cpp`; PAGES §4.6.9, S11.4.a). `record_load`
  writes one load into en-proto's `ContentView`, which en-overlay's space publishes: the shipped cast in the realm
  (`shipped_index`, the shipped index alone whatever the overrides hold; test personas only in the tests' realm),
  whether the shipped pack holds knowledge and event rules (told as included, never counted, SP5); each override file
  by its path relative to the folder (en-proto's `shown_path`, PV5) with its state at that load (Loaded, a layer Refused
  alone, Kept where its version before stays in use, or after a refused load Refused for the files its errors name
  and Waiting for the rest) and its problems by
  line in the content layer's fixed words (a layer's from `layer_findings()`, the rest from the load's errors or
  `content_warnings()`); the errors that name no file of the folder on a row of their own; disable.toml's personas from
  the content in use; and the load itself, newest first (20 kept). `record_left_out` takes what the shell left out of
  the folder. Never a value of a file.
- **Identity** (`identity.hpp`, `src/identity/`; O45, NPC §2.3). A character binds by its NpcParam row, else a non-zero
  entity id; never by name. `Realm::Game` (the DLL's) leaves `test_only` personas out whatever an override gives them,
  so they never resolve in game; `Realm::Eval` (the self-test, the eval, the tests) keeps them. The tests' overrides
  folder, `tests/scenarios/talk/overrides/`, binds the test persona to the fake game's invented row 81100. The
  directory compiles each stage's `when` with v0.1's predicates: the active stage is the last whose `when` holds, and a
  `when` they refuse (flag(), boss(), stage(), region()) is Unknown, so its stage is active only
  if it only restricts (§3.2; a stage the NPC's knowledge file names in a `during()` or `since()` shows something of
  its own, as one with a showing field does: `load_content` marks it so); the core's conversation takes the stage
  from the knowledge's view instead (below), whose predicates read the catalogue. v0.2 reads no text or params: no `expect_name_id` check, and the name is the record's
  `display_name_fallback`.
- **The conversation** (`conversation.hpp`, `src/conversation/`; NPC §5, §6, §8.4, §8.7, §10.5; DESIGN §8). A pure
  object the core steps after Augur on every input, with the newest snapshot, the lifecycle, the ladder and the
  Tarnished's engagements from Augur's events:
  - the talk key's target by rules 3 to 5 of §5.2 (rules 0 to 2 wait for own-initiative lines and S3, 6 for v0.6),
    with the character the game's own offer is with between the lock-on and the cone, while the offer is on screen or
    its showing was not read (WHY§1350); the hint's 500 ms lead; `conversable` (§5.3) and `safe_context` (§5.4: L3 or above, a world, not dormant, the
    Tarnished up and on foot, no boss, no combat, no hostile within 12 m or an engaged one within 25 m, both waived in
    the Roundtable, the HUD at Default with no banner); the talk observer failing closed (DESIGN §8.7, §5.8: the HUD at
    Default, 3 s free of the pop-up's talk id, the talk camera, the HUD at PopupMenu and the talk record's speaker, 3 s
    since the persona came within 8 m; where the build reads the offer, the 3 s start only when the offer comes back
    after the talk, or 5 s after it if it does not, WHY§1340); the refusals' toasts (§5.1);
  - NPC §6.1's states (Closed, Open, Awaiting, Streaming, Paging, Held, Ending) and §6.2's timers: the card at 350 ms,
    20 s from the line to the "…" page, the cut-off's 2 s, the native hold's 1.5 s and 10 s and the hidden's 30 s, 12 m
    for 2 s, danger's 10 s, 120 s idle (from the last line, or the last typing), 2 s unresolvable, the draft's 60 s,
    3 s of quiet barks; queue-don't-cancel (§6.3); one request in flight, ids from `kConversationRequests` (1 << 48)
    up; the lint's regeneration once, then the persona's deflection (§8.4); a failed request or render: the "…" page, never committed, with its class's toast;
  - commit on display (§8.7): the first PageShown of a reply's page creates its NpcSaid and each later one grows it;
    a page never acknowledged is never committed; acks of the last reply are taken 500 ms after an end; a duplicate is
    ignored; Tab ends a hold no sooner than 300 ms after its first frame, and a skip names its page, so a late one
    never ends the next; the history strip and the next prompt read only committed text;
  - the endings (§5.7), each committed as ConversationEnded with its counts; the input epoch moves on an opening and
    an end; the memory job waits for v0.3. Esc acts on the box only while it is open (WHY§461; the owner, GraceUI's
    G39 (c)): with nothing pending it ends the conversation, with a reply pending it closes the box and the reply
    paces out, then the conversation ends; there is no second Esc, and an Esc that reaches the core with the box
    closed changes nothing. The box opened again on the same target while the reply paces keeps the conversation;
  - danger closes the box at once (the overlay answers `Close{Shut, draft}`, the draft kept for the target) while the
    pages pace on; a threat (the Tarnished down or riding, a boss, combat, hostiles near, a drop in HP) for 10 s ends
    the conversation; a menu or a hidden overlay closes the box and holds the pages instead (impl). `danger()` is the
    narrower word EldenNet claims to GraceUI, which closes every view: down, a boss, locked on, in a fight, or health
    lost in the last 3 s;
  - a line sent that still waits when the talk ends (behind a reply, a pick or a gap in the readings) comes back as the
    next box's draft, before what was typed since; nothing sends it but the player (WHY§1822);
- **The event log** (`event_log.hpp`): the conversation answers its commits, and the core applies them in the same
  step to `MemoryLog`, v0.2's log in memory behind the store's interface (`EventStore`; the newest 4,096 events).
- **Toasts** (`toasts.hpp`): NPC §10.5's policy, in the core. The words (DESIGN §2.7's and ours, drafts until the owner
  approves them): "They have nothing to say to you." (2 s), "(Name will not speak with you)", "(Name is asleep.)",
  "(Name does not stir.)", "Not now: danger is near.", "The moment has passed.", "No answer: provider timed out", "API
  key rejected: paste it again on AI › Models and servers" (O120), "Provider rate limit, try again shortly", "No answer: the
  provider failed", "No answer: the conversation's prompt could not be made", "No answer: no model is ready", "Chat
  cannot take the keyboard just now.", "Conversation paused: part of the game EldenNet reads stopped working.",
  "Conversation closed after a fault in EldenNet." A box GraceUI refused names the holder by the id GraceUI gives
  (WHY§442): "Chat cannot take the keyboard: GraceUI's menu has the controls." (`graceui`), "Chat cannot take the
  keyboard: another mod (‹id›) has the controls." (an id as GraceUI checks one: 3 to 32 of a-z, 0-9 and '-'), "Chat
  cannot take the keyboard: another mod has the controls." (anything else); a not-now box its reason: "Chat cannot take
  the keyboard: danger is near.", "Chat cannot take the keyboard while the game loads.", "Chat cannot take the keyboard
  while a game menu is open.", and the generic words for not ready or any other.
- **The core** (`core.hpp`). `Core()` uses the built-in speech parts (`BuiltinSpeech`: part A's, below),
  `Core(SpeechParts)` the caller's (the tests' stubs); `load_content(files, realm)` loads content (on any error the old
  stays); before any load no persona exists and no conversation opens. `directory()`, `log()` and `conversation()`
  are for the debug view and the tests. A load is `make_content(files, realm)` (`content_parts.hpp`: everything read,
  checked and compiled, from the files alone) and `take_content(parts)`, which puts them in the core; the parts are
  values, so the eval makes a set once and gives each run's core a copy (en-tools' `lib/content_once.hpp`).

## The first conversation at run time: parts A and B together (WHY§364, WHY§388)

How the pieces fit once joined. Speech and the prompt are part A's (`src/speech/README.md`, `src/prompt/README.md`),
the conversation part B's (above); the core holds both.

- **Loading.** The shell hands `Core::load_content` the shipped files and then the overrides folder's. The shipped
  pack is built in at configure time (`builtin_content()`: `identity/`, `personas/`, `lexicon/*.toml` and
  `prompts/*/*.md|j2`), so the DLL and the Windows tests read no path for it. `load_content` (content.hpp) checks the
  index and the records and keeps every other file as `others`, the overrides applied; `load_speech`
  (`speech_content.hpp`) then loads `prompts/` into a `DialoguePrompt` (every block's part, the five registers, a clean
  lint) and `lexicon/banned.toml` and `safety.toml` into a `SpeechLint`, and runs block 2's content lint: each enabled
  persona's block 2, rendered alone at each of its stages, past its 130 tokens is an error for shipped content and a
  `test_only` persona, and a warning for the player's own record (`content_warnings()`), which still renders. Any error
  refuses the whole pack and the old content stays, whichever speech parts the core was given. On success the
  built-in lint and prompt forward to the new pair; a reply already open keeps the lexicon it opened with.
- **A line.** Submit commits PlayerSaid and opens the reply's three objects: the `SentenceStream` (the persona's own
  names, for step 5's "Name:"), the `ReplyLint` (its openers, its tics with their `max_per_conversation`, its names and
  forms of address as the turn's proper nouns, its own names for third-person self-reference, and the tally carried
  from the last reply) and the `ReplyPager` (its `reply_words_max`). The prompt is rendered from
  `Persona::resolved(stage)`, which is exactly the fields the renderer reads (`kRecordFields`), with this
  conversation's committed history, the previous one's last lines, the recap, the scene (block 9's time of day), the
  regeneration's reminder and the tally; block 5b's `tied` and `land` come from the knowledge's view (below), and block 9 has the "you, now" line. `dialogue_request()`
  makes the request (the dialogue slot, the two stop sequences), and `Outputs::requests` carries it. A render that
  fails sends nothing: the "…" page and its toast.
- **The addressee** (S13.2.h; NPC §9.2, O97). A line sent with no `@` name first goes to `pick()`. When the
  `decisions` slot has a model (`NetHealth::decisions`, with its first-token bound; bark_live's, and so dialogue's, where it
  names none) and another profiled
  hearer that would open a conversation stands within 8 m (`T::kReachM`), the line waits for a decision call
  (`addressee.hpp`: task `player_addressee`, template `prompts/decisions/20_addressee.j2`). The options are the partner
  and the 11 nearest others, labelled A, B and on by distance, each with its `public.summary` at its stage (personas
  hold no `brief`); the line names them by label, each whole name replaced, longest first, case and accents aside; the
  partner's last line goes with them. The rule and the fallback is the partner: at the bound, counted from the line
  sent, on a failed call or on a key never offered, the partner answers. The partner's pick answers as before, its
  first page counted from the line sent; another's, still in hearing, ends the conversation with `retarget` and opens
  one with the pick, the line its first. While it runs the box shows the line as a picking row
  (`HistoryLine::picking`); a line sent meanwhile waits, to go through its own pick after the partner's reply, or to
  come back as the new box's draft after a retarget; Esc cancels the call and keeps the line as the draft. Each call
  is noted for AI › Payloads (`CallNote::Decision`: a `decision` row of its own), and its end, in time or after the
  conversation cancelled it, goes out in `ConversationOutput::decided`; the core writes it as the call's one row in
  the playthrough's `decisions` table (`StorePath::decision`, `db::PutDecision`; ARCH §11.8): the labels, the pick,
  its probability where logprobs gave one, `chat` or `rules`, the latency and the prompt's hash, never a name.
- **The stream.** Each Delta goes to `feed()`, which gives a sentence out one delta after its boundary; Ended's
  `finish()` gives the last. Each sentence goes through the lint, in order: `Pass` into the pager; `Drop` (a
  duplicate, or one the opener rule emptied) left out; `Regenerate` (a hard hit in the first sentence of a first try)
  cancels the stream and sends the line again once, with block 11's reminder for the list that hit and a fresh stream,
  lint and pager, within the same 20 s; `Deflect` (the regeneration's first sentence hits too) cancels it and pages the
  persona's least recently used deflection (`DeflectionRing`, one per persona for the session; the store keeps its
  order from v0.3); `Stop` (a hit later) cancels it, and the reply ends at the sentence before. The sanitizer's
  `Flow::Stop` (a run-on, the 4 KB cap) cancels too; `IntentOnly` (a trailer) ends the sentences and reads on for the
  intent. The pager's `Take::Full` or `Take::Over`, whichever comes first, fills the reply and cancels the stream.
  The reply's Recall line (O181), which the sanitizer drops, goes to the calls' record once whole (a `CallNote` of
  kind `RecallLine`, for the reply's trace; nothing else keeps it); a reply whose stream ends with a closed Recall line
  and no sentence after it regenerates once with no reminder, then deflects, as a first sentence's hard hit does; so
  does one the opener rule left with interjections alone (the lint's `end()`, WHY§809). The provider's path stays
  for a provider's own failures, and for a reply that gave no sentence for no reason of its own text.
- **Pages.** Each step pumps the reply: page 1 is asked for once a sentence is in (the pager may wait 250 ms for a
  second that fits), and the next when a page's hold ends (`clamp(1200 + 55 × chars, 2000, 6500)`, 400 ms more after
  "..."; Tab's Skip no sooner than 300 ms after its first frame). `Page::last` is set only on a page sealed after the
  reply ended or filled. A page sealed while the reply still streamed is not, so once no sentence follows, the
  conversation asks the pager for the page after the one up: nothing left, and the page up is marked last, so a queued
  line goes as soon as it shows (at once if it has), not when its hold ends (NPC §6.3, WHY§432); a page left is sealed
  then, which, with no sentence to come, is the page the hold's end would seal. A page's first `PageShown` commits it
  (commit on display).
- **The tally.** Whenever a reply ends (its last page, a cut-off, a failure, a hold dropped), the conversation keeps
  its lint's tally (the opener used, each tic's count, the tic spent most recently, the told name's uses) and hands it
  to the next reply's lint and prompt: block 11 notes that one tic, the newest, beside the reminder, after its Recall
  ask (O181; 130 tokens at most).
- **The stubs** (`stubs.hpp`) stay for the tests that want a reply's path without the real rules: the conversation's
  rig and `test_core_wiring.cpp` build a `Conversation` or `Core(SpeechParts)` on `StubSpeech`.

## Quest and world awareness, and the pilot (S11.3.c, d; WHY§364)

- **The pilot** (`content/eldenring/personas/kale.toml`, NPC §3.4): Kalé, a travelling merchant met early, in our own
  words from the design and our notes, `review = "pending"` until the owner reads it field by field. His index row holds
  the design's leads (NPC §2.1: an NpcParam row and his flag block, unverified; the doubtful entity lead is left out);
  his one later stage, `howl_told`, waits on a placeholder alias, unresolved in the catalogue, so it never shows in game
  before S6. His voice is shorter than the design's draft, so that block 4 keeps within its 230 tokens.
- **The world files** (`knowledge.hpp`): `flags/catalog.toml` (MEM §6.1: the aliases v0.2's content uses, each a lead,
  `verified = false`), `regions.toml` (NPC §9.5's keys and Sky column), `world/stages.toml` (MEM §12.4's nine stages,
  their lines our own) and `world/tracks.toml` (Tanith's two steps). `Knowledge::build` checks them and compiles every
  predicate (MEM §6.5: an unknown alias, a number in `flag()`, `knows()`, a world stage's `!` or `stage()` (W1), a
  cycle, a region or a world stage that does not exist are load errors, in fixed words); its errors refuse the pack.
- **Evaluation** (MEM §6.6, §12.3, §12.5, §12.6): three values, Kleene's; an alias Unknown before the playthrough's
  first frame, unverified or invalid; a world stage of spoiler ≥ 2 holds only with every flag atom verified (§7.4);
  each persona's active stage by NPC §3.2; `known(P)` by the six paths, absence silent; `ground()` block 5b's lines
  (own affairs, then tied, then rank; four at most within 200 tokens; the rest kept by id for block 7's topic offers,
  v0.3), the persona's tie line before the world's. No prompt names what a persona must not say, and nothing filters
  model text (O36, O86).
- **The core** (`core.hpp`): a load builds the knowledge and a watch list of the catalogue's verified, resolved
  aliases for the realm; the next step sends it as SetWatchFlags if it is not empty. In game nothing is verified before
  S6, so nothing is sent and every alias stays Unknown: the pilot speaks from his road alone. A `ci:` evidence (test
  content) verifies in the eval's realm only: `tests/scenarios/talk/pilot-overrides/` gives the tests and the eval a
  catalogue of invented ids so, and binds the pilot to the fake game's invented row 81200. A FlagFrame of the list's
  version gives the flag state; a change of it, the view (`known_view()`) the conversation reads: the active stage and
  block 5b. A new playthrough and the title forget the frame.
- **The "you, now" line** (NPC §7.3; O35): `you_now()`, the partner's wounds by DESIGN §5.5's bands and "in the thick of
  a fight" when the Tarnished struck it in the last 8 s; nothing when calm; statuses wait for S8.
- **Behaviour** (`behaviour.hpp`, ARCH §11.5): `features` and `range` with their defaults and bounds, set by
  `Core::set_behaviour` (one out of bounds refused, the old kept). v0.2 reads `features.chat` (off: no hint, the key
  opens nothing, an open conversation ends `closed` at the next step) and `features.self_awareness` (off: no "you, now"
  line); the rest wait for the lines they govern. The DLL's settings.toml reader hands them over at the start and a
  pages' change of a `features.*` or `range.*` key at the next step (src/eldennet/README.md).
- **Content lints at load** (speech_content.hpp): block 2 and block 4 within their caps, and PL4's and PL5's wording
  (banned words in prompt-facing fields and stage texts, quoted sample lines, subjects and stirs as noun phrases;
  effect adjectives warned), errors for shipped and test content, warnings for the player's own.

## The player's own layer and the draft helper (`profile.hpp`; NPC §4.5, §4.7, §4.8; S7.2.b)

- **The file.** `layers/persona-<id>.toml` in the overrides folder (NPC §4.7's name for it), the player's alone: a
  shipped one refuses the pack. `schema = 1`, `target = "persona:<id>"` (the path's), `rev`, `base_hash` (the shipped
  record's FNV-1a, `record_hash`), `drafted = "assisted"` once a draft was taken (PL12), and the four fields a layer may
  set: `instructions`, `subjects` (in place of the shipped list), `register` and `reply_words_max`. `layer_text` writes
  what `read_layer` reads back; a line break or a tab in the text becomes a space (one paragraph).
- **The load.** `load_content` reads each layer with PL1's schema and caps into `ContentPack::layers`, its findings into
  `layer_findings`: an error refuses that layer alone, never the pack. The core, once the speech parts load, runs
  `apply_layers`: the wording of the notes and the subjects against the pack's lexicon (template marks and the safety
  list's fingerprints errors; a banned word, a quoted line, an effect word and a subject that is no noun phrase
  warnings) and block 4 rendered with the layer (past its 230 a warning for the player's own, WHY§472: the pilot's voice
  leaves about six tokens). A layer with no error is merged into its persona (`Persona::layer`; the typed register and
  reply length take its values; `resolved()` renders its instructions and register); `Persona::record` stays the shipped
  file, so the shipped lints never see the player's text (`resolved(i, false)` for them). Every finding joins the
  content's warnings (`to_content_error`, "refused: " before an error's words) and `Core::layer_findings()`.
- **The editor's check.** `check_layer(files, candidate)` runs the same load over the shell's files with the candidate
  in place of the file of its path, and answers the candidate's findings alone (`ContentDown` when nothing loads);
  `words()` gives each its words for the editor, never a value of the file.
- **The draft helper.** `draft_messages` renders `prompts/draft/10_profile.j2` (ours) from the player's notes (400
  characters at most), a fixed phrase of the profile's kind and the player's own current notes and subjects, nothing
  else; `draft_schema()` holds the reply to the two fields. `read_draft` keeps them within their caps (cut at a
  sentence's end; subjects past ten words or the eighth left out), drops a sentence or a subject naming someone neither
  the notes nor the current text hold (a capitalised word that is not the first; "I" is no name), and discards the whole
  draft on a word of the safety list.

## The model calls' record and Pause AI (`calls.hpp`; PAGES §4.6.1, §4.6.2; D15, D18; S11.4.a)

- **The record.** `CallRecord` builds en-proto's `CallsView` (its rows newest first, 20 kept or 200 with
  `debug.panel`, and the session's usage) from what the DLL tells it on T6, with the time since T1's start: each
  request it hands the model client (`sent`; `not_sent` for one the client did not take), each of the client's events
  (`event`: Started, Ended, ModelsEnded; the self-test's requests and every model list are made rows at their first
  event, from the `CallStart` the DLL gives), and each step of the core (`record_step`: the conversation's notes, then
  the pages committed on display). A reply is one row: en-llm's retries, fallback and backups are one request's
  attempts, and the lint's regeneration joins its reply's row (`CallNote::Sent` with the same reply), its attempts,
  tokens and cost summed, the times and the model the last request's. The outcome (PAGES' words): a page shown first
  (fallback model when the answer came from another model than the request's first attempt, the first failure's class
  kept), then waiting, then the end's class (timed out, refused, failed; stopped or answered with nothing shown is not
  shown; the self-test, a model list and a draft answered). A page committed after the end turns not shown to shown;
  a deflection (`CallNote::Withheld`) keeps its row not shown, with no text. A decision call (`CallNote::Decision`) is
  a row of its own, `decision`, ended by its pick: answered, or the class of the failure the rules stood in for
  (stopped is not shown); a pick carries no tokens, cost or first token, and it went out if its Started came. The usage counts every call of the
  session: tokens and costs where reported (D18), failures as the rows stand now, own-initiative calls in the last
  hour, and the client's own count of the hour against `budget.requests_per_hour` (`hour`). PV4: the only text a row
  holds is the displayed pages, cut at 2,048 bytes; nothing is read from a request or a result's text or message, and
  a model id that looks like a path is left out (PV5). `withdraw` takes back a request refused before it left (Pause
  AI): no call, so no row.
- **The traces** (System › Traces; en-proto's `TracesView`, `traces()`): the same rows' lines (a reply, an
  own-initiative line, a call-out reply), as many as the view keeps and held apart from the rows, so that no other call
  pushes a line out. Each row's `queue_ms` is its first request's wait from the row's send to its first attempt (the
  client's start, its end less its total, then the first attempt's `sent_at`), known at that request's end, and none for
  one that never left; `first_page_ms` is from the send to the commit of its first page (`shown`, now with the step's
  time), whatever the page said, so a deflection's counts too; the verdict is en-proto's rule by that page. The summary
  counts the session's calls for a line, those whose first page showed and those that ended with none (a page after the
  end moves one back), and the median and 90th percentile of the newest 4,096 first pages (the 90th from 10 on) and
  the median of their first tokens, each sample taken once. A trace holds no text.
- **Pause AI** (`CoreInput::Pause`, `State::ai_paused`): a session flag, off in every new core and never stored. On,
  the ladder stands at L2 (the reason "AI paused", en-proto's `kAiPausedReason`): speech is off, so the box closes as
  when the ladder falls, a line sent gets the "…" page, a lint's regeneration is not sent ("No answer: no model is
  ready"), and the core drops any request it would send (with its note), as it does while gated (C4). The handle's gate
  (`ai_allowed`) stays the gate's: a call already sent ends as it ends. Off, the ladder climbs back to what the rest
  of the state gives (L4, L3 with an optional group tripped, L2 without a healthy model); L1 stays for the session.

## Memory: the store in the core (v0.3 slice 2; MEM §1.5, §2.2, §8.3, §8.6, §9.1; ARCH §9)

- **The facts** (`facts.hpp`, `src/memory/facts.cpp`; MEM §2.2). `fold_fact(facts, event, how)` is the one fold: a
  meeting (a ConversationEnded with a line of the persona's committed, or a NativeTalkEnded with it; merged within
  10 min of play), `seen_count`, `times_attacked`, `fought_beside` and its last boss, `seen_player_die` (witnessed),
  `stage_seen`, `world_seen` (the union of the meetings' `known`, the higher certainty kept: fact, rumour, belief) with
  `world_seen_pt`, and `world_cued` from an NpcSaid's `cue`. `fold_all(events)` is the recomputation over a journey's
  events in id order; each perceiver comes from en-augur's `perceivers`, so the core never reads an audience itself.
- **The key** (`store_path.hpp`, MEM §8.3): `playthrough_key(account, slot, name, archetype, gift)`, BLAKE3's keyed
  mode under `derive_key("eldennet playthrough fp v1")` over the account (u64 LE), the slot, the name's UTF-16LE code
  units with their count, the archetype and the gift; `name_hash` is BLAKE3 over the same code units. The name goes no
  further.
- **The store path** (`StorePath`, `src/memory/store_path.cpp`). `CoreInput::Account` attaches the account the shell
  found (never logged) and the reason for its pick (MEM §8.2: `one`, `newest`, `changed`), which each Open carries
  for the file's `meta`; `features.memory` off, or no account, means no store, and the world follows at once.
  Otherwise:
  - a playthrough's start sends Open, and the lifecycle waits in Playthrough for its answer. A Busy open is retried
    3 times, 1 s apart (the store's own 2 s busy timeout inside each); then, as after any other failure, memory is off
    for the session with one toast, and the world goes on;
  - on Opened (or Resolved) the core refolds the journey's facts from EventsForFold, writes them back with PutFacts
    when the file says they are stale, and only then lifts the writes it held;
  - a Choice: the world goes on, named chat is refused with a status toast (`kChoicePending`), and writes wait in a
    buffer of 4,096 (the oldest non-speech dropped first; a later page joins its held reply) until
    `CoreInput::MemoryChoice` answers; there is no answer of the core's own, and the summary
    (`store().choice()`, O144's) is for the panel (slice 3);
  - each P event of the step (Augur's own, and the knowledge subscriber's StageChanged with its stages' ids `{from,
    to}`) is an Append with its frozen audience (en-augur's `freeze_into`) and the facts its fold moved. The
    conversation's commits give each conversation's row (ConvOpen, ConvClose with the core's own end word), its lines
    (PlayerSaid; NpcSaid with its pages' ends and pts, each end the text's length to that page in code points, as
    SQLite's `length()` and the trim's `substr()` count) and each later page (AppendPage). Ids come from the file's
    counters; a conversation of the session maps to its file row;
  - speech goes out in the step it happens, with whatever was queued before it; other writes go out at most every
    250 ms. A JourneyChanged into a later journey starts that journey's facts;
  - a Tripped answer, at any time, leaves memory off for the session, with a toast naming the cause.
- **Block 8 and block 6 (a)** (`memory.hpp`, `src/memory/journal.cpp`; MEM §2.3, §2.4, §4). A journal version's
  keepsakes are the core's JSON (`journal_of`, `keepsakes_json`); the protected keepsake is the heaviest about the
  Tarnished at 0.7 or more, the older on a tie. Each persona's bundle (its journal, the tail of its last ended
  conversation, its pending count) is asked for at PersonaApproached, at a conversation's start and again after its
  end; a turn whose bundle is not back goes without it. `tarnished_block` composes block 8 in MEM §4.3's order and
  words: the told name and the facts in words on one paragraph (MEM §2.2's table; a first meeting's place and a boss
  without a shown name are left out until their names are known), the disposition (MEM §2.4), the lived lines, what
  the last talk left it feeling (told in a talk's first exchange, within six hours of play), the summary, the titles of
  what the two have talked through before (`add_settled`; from the last talk's `shown_context`), then the keepsakes seen,
  said and proved, said, each heaviest first, at most 7. It is held to 450 tokens by MEM §4.4's order
  (the lightest keepsakes down to the protected one, then the facts other than the name, the meetings and the
  attacks), with 40 more for each memory brought back (below), and the prompt's own trim takes block 8's lightest
  keepsakes after block 6 (a)'s lines. Block 6 (a) comes from the file while it is open, across sessions, under
  "(things have moved on since)" when `stage_seen` differs from the active stage; without the store, block 8 is empty
  and the tail is this session's. Block 6 (c) has no lines before own-initiative lines (v0.4, O147).
- **Recall** (`remind.hpp`, `src/memory/remind.cpp`; O283, O284; proposal 0023). Every memory is a row of the store,
  so a persona may have thousands; a reply holds as many as `memory.lines` says (3 to 16, at first 8). Three are always
  there for their weight. The rest are what the moment brings back, under "You remember of this:", the best one last:
  - each memory has numbers from the search model (`en-recall`, `MeaningSearch`), made by the store in idle time. The
    line, and the line with the one before it, are read when the reply is asked for. What is at least `least` alike is
    brought back; else what shares its rarer words (BM25 over text and subjects); else what shares a subject key.
    Without the model, words and keys serve alone;
  - weight, who is there, the place and what the last two replies used move the order a little. What is as near as
    `twin` to one already chosen waits behind the rest, and only the very same words are told once: to a search model an
    opposite is as near as a second telling;
  - the keys looked from are those the talk itself is about (`turn_keys`' last argument), never who stands by, the
    region or what is new in the land (WHY§2100). The same ones are stored with the reply;
  - the log's `memory_recall` line has counts, the way each came and how long it took, never a word of a memory.
- **News since the last meeting** (`knowledge.hpp`'s `since_line`, `cue`; `news_lint.hpp`; MEM §12.6, §12.7,
  §12.13; O30, O147). From what the store holds of the persona (`world_seen`, `world_seen_pt`, `world_cued`, the
  proved claims block 8 renders) and the flag frame:
  - the since-line, fixed at a conversation's first framed turn, names at most two items known now and absent from
    `world_seen` (in block 5b's selection order) within 55 tokens, and nothing at a first meeting;
  - the reaction cue, at each framed turn: own stake, then the Tarnished's part (not for a close persona), then local
    talk (eager alone, Near alone, within 6 h of play of the meeting that recorded `known`), skipping an item cued
    within the 60 s news cooldown. It is one of four fixed strings (`kCueStrings`, held to block 7's template word for
    word), followed by the item's own line under its certainty label when block 5b does not show it;
  - the reply rendered with a cue carries it on its NpcSaid when its first line shows, and `world_cued` folds it;
  - each conversation records `shown_context` (block 5b's, the since-line's and the cued items by id with their
    certainty, the cue marked, block 9's "just now" lines, and the numbers of the armour and weapon the persona last
    saw on the Tarnished, for the next talk's block 9, within 4,096 bytes) and, when it had a frame, its end's
    `known` (at most 24 items with their certainties), from which `world_seen` folds.
  World topic offers in block 7 wait for the knowledge base (v0.5), and greetings carrying a cue for own-initiative
  lines (v0.4, O147). A short holding a term locked now is not yet left out: the lexicon's locked set comes with v0.5.
- **The memory job** (`memory_job.hpp`, `src/memory/memory_job.cpp`, `src/memory/validate.cpp`,
  `prompts/memory/01` to `06`; MEM §2.5, §2.6, §3; DESIGN §10.3):
  - a conversation's end with at least 2 lines of the Tarnished's and 4 committed queues the persona's job (UpsertJob),
    or merges into its open one (attempts reset); a running job takes the merge once it ends;
  - one job at a time, oldest first, after 10 s of calm in a world whose gate is open, with no fight, no rollback
    choice and memory on (the core knows no provider's kind yet, so a cloud's rules hold), on the `memory` slot with
    MEM §3.5's schema and request ids of its own (from 2^50);
  - the input (MEM §3.3): the brief and honesty, the stage's gist and road with the news new at the queued
    conversation, the journal with the protected keepsake marked, the talk (L, at most 60), the notes (N: MEM §2.6's
    kinds and words, at most 10, newest first, each with when it happened), the context (C: `shown_context`'s world
    items as "(knew|heard|believed) short" and its "just now" lines, at most 12), and the checks offered (`slew:<boss>`
    when the Tarnished named that boss in a line of theirs, `great_runes>=n`, `name`);
  - older memories the talk touches are shown to the job (`JobInput::older`, at most 8), so that it changes what it has
    and doesn't write it twice;
  - the reply (MEM §3.6): parsed (the last balanced object when wrapped), the summary's unfit sentences out and its
    length held, the keepsakes checked (refs and basis, no gendered pronoun about the Tarnished, the world model's
    own dropped, unoffered checks removed, a weight as one of four words (passing, lasting, weighty, never forgotten)
    and moved by 0.2 at most, at most 5 new, the protected one kept, 8 on the short list), each with 2 to 5 `subjects`
    it is found by, what is `over` marked so, claims promoted, the told name taken only from the Tarnished's own lines
    (verified when it is the save's), the character's name kept out of a journal with no told name, and the feeling
    moved by one step at most. Then one CommitJournal (the version, the watermark, the job done, the verified facts)
    and the persona's bundle again;
  - MEM §2.3's schema-bound fields (O202; since 2026-12-05): the model gives each keepsake an `emotion` and at most two
    `tags`, each from its closed list (`kKeepsakeEmotions`, `kKeepsakeTags`): a feeling off the list becomes calm and a
    tag off it or past two is removed, each counted (`Validated::off_list`), and a rewrite that gives none keeps its
    earlier ones; code sets `type` (the strongest kind cited: death, fight, deed, talk), `actors` (the cited
    events' subjects and objects, the keeper and `mute` left out), `place` (the newest cited event's) and `keys` (the
    cited lines' subject keys), and a rewrite keeps what its earlier evidence gave. `refs` are stored by ids that hold
    across jobs (`e:<event>`, `u:<unit>`, `i:<item>`, `c:<conversation>`), a journal's older job-local refs dropped at
    its next rewrite; a new keepsake citing the very events another new one cites is the same moment, dropped
    (`Validated::same_moment`), but where all they cite is the talk's lines, only if more than half of the shorter one's
    words are the other's too. A turn's keys are its reply's: the conversation stores the ones the talk is about
    (`Knowledge::turn_keys`) in the NpcSaid's payload (`keys`), and the job gives the Tarnished's line those of the
    reply that answered it. Notes and context lines take theirs from `InputCtx::event_keys` and `context_keys`;
  - a new memory of the Tarnished that cites the persona's own line alone takes the Tarnished's next line beside it
    where that line agrees or speaks of the same, asks nothing and denies nothing (`answer_to`): what two agreed on
    rests on both, and the model often cites one (WHY§2101);
  - a failed reply is retried twice, at +5 s and +30 s, with its reminder line, one cut off at its length asked for
    shorter; then deferred, parked after 6 attempts;
  - claims are also promoted at render (`BlockNow::proved`), so a claim proved since the last job shows as proved.
  The Great Runes are not read in v0.3, so `great_runes>=n` never holds yet; the lexicon's locked terms (MEM §3.6
  step 4) come with v0.5.
- **The lived layer** (`lived.hpp`, `src/memory/lived.cpp`, `prompts/lived/01` and `02`; MEM §13; proposal 0004):
  one versioned record per journey and NPC (`towards`, `aims`, `learned`, `self`, `manner`), in its own words, each
  part citing the journal's keepsakes. It is due once the journal has gained 3 new or rewritten keepsakes, changed
  its protected keepsake or moved its disposition (counted at each journal commit, in RAM), and its job runs at a
  quiet moment only: no journal job waiting, 30 s of calm, no conversation with the NPC open, at most once per NPC
  per 2 h of play. Its input is what the NPC's own prompt would show it; validation holds each part to its tier
  (moderate: a cited memory with its person, 2 memories for an aim or a lesson, a lesson on a seen memory or a proved
  claim, one change each; rare: `self` on 3 memories of 0.7 from 2 scenes, once per 10 h; sustained: `manner` on 3
  memories with the Tarnished from 3 meetings, once per 5 h), a feeling to its trust's side (the Tarnished's trust
  being the disposition) and the caps; then one CommitLived. It renders in block 8 after the disposition, under "Since
  then, in your own words:", the Tarnished's entry first, within 100 tokens. A failure is retried twice, then waits
  10 min of play; after 4 attempts it waits for the journal to change again. Left for later: the due job kept in the
  file (`memory_jobs.kind = lived`: here it is held in RAM, so a reload forgets a due update until the journal moves
  again), what the layer supersedes in block 3, and scenes and meetings read from the cited keepsakes' events (here a
  keepsake's `since_pt` stands for its scene).
- **Its words** (drafts for the owner): `kChoicePending` "(Not yet: EldenNet is waiting for your answer about this
  save.)"; `kBackupRestored` "EldenNet's memory file was damaged, so its newest backup was restored."; `kMemoryAnew`
  "EldenNet's memory file was damaged and had no backup, so a new one was started."; `kLowDisk` "Less than 200 MB of
  disk is free: EldenNet may stop saving memories."; and `memory_off_text(cause, for_session)`, "Memory is off for
  this session: ", or "Memory is off until you load your character again: " where the next load opens the file anew,
  with "its file is in use by another program.", "the disk is full.", "its file is damaged. The newest backup will be
  used next time.", "its file was made by a newer EldenNet." or "its file could not be read or written.".
  `memory_troubles()` gives the pages the same words for as long as they hold, with what to do, and `kMemoryNextLoad`
  "Memory starts when you next load your character.", which is no toast; and since slice 3 `kMemoryBehind` "Memory is
  behind; recent events are not being saved." and `kNoAccount` "Memory is off for this session: no Elden Ring save
  folder was found.".
- **The shell's part** (slice 3): `CoreInput::Account{0}` says the shell found no account (MEM §8.2 step 4), toasted
  once at the first playthrough; `CoreInput::StoreBacklog{behind, pages_held}` is the spill ring's state, `behind`
  toasting as it turns on and `pages_held` holding the reply's pages as a hidden overlay does (§5.8's 30 s), so a shown
  line is never lost; `present()` names the personas perceived in the newest snapshot (the pages' Nearby).
- **The rollback choice's panel** (`choice.hpp`; MEM §9.1, O144, WHY§690): UiModel's `choice` while the store waits
  and the moment is calm (`Conversation::calm`: a world, not loading, safe_context's clauses but the ladder's), in our
  words from the summary (the save's play time and journey against the file's, up to eight items after the cut by who
  and when, the stages undone by whose story, the counts, the answers explained) and the three answers, Forget first.
  `UiEvent::Choose` with the panel's id resolves it; `ChoiceClosed` (danger, a load, the player's exit, refused input)
  takes it down until 10 s of calm have passed, or the talk key asks again. There is no answer of the core's own.
- **Forget** (`CoreInput::Forget`; MEM §9.5; PAGES §4.6.5): from the pages' one command path, refused unless the file
  is open on that journey and no conversation is open (`can_forget`); the store path sends it at once (a backup
  first, in en-store) and drops its facts, bundles, open jobs and news for the persona, or for the whole journey.

## Who may speak (v0.4 slice 1; NPC §1.3, §1.4, §2.2, §2.3, §4.1–§4.4; O158, O161, O162, O166)

v0.4 is built offline (O158): who may speak is decided here, and nothing schedules a line yet (slice 2).

- **speech.toml** (`speech_table.hpp`): `perceivable`, `may_speak`, `may_remember`, `hint` and `brief` by
  `persona_row` > `persona` > `param` > `range` (the narrowest first) > `model` > `[default]`, `[default]` holding only
  for a character that resolved to nothing. Two entries of equal specificity for one key are an error; a persona the
  pack does not hold is a warning.
- **The cards** (`cards.hpp`): `identity/archetypes.toml` (order, switches, the fallback), one file per card in
  `archetypes/`, `identity/humanoid_models.toml`; NPC §4.1's schema and caps (and `review`, O166: every shipped card
  `pending`); `card_hash` = BLAKE3 over canonical TOML without `seed`, `subjects` and `review`, 8 hex digits; the
  variant by BLAKE3 over the entity (else the handle) and the hash, weighted. The load lints: the fallback with no match
  and the others with one, ranges disjoint, no persona row in a card's row or range, and seed rules 1 to 9
  (gender-neutral everywhere, amnesia, "Tarnished" at most once a key and never in a line that serves any opponent,
  lexicon-only proper nouns, `lexicon/signature.toml`'s fingerprints, one breath, `lexicon/context_words.toml` with each
  card's exemptions, no friendly greeting outside `greet_npc` and no hard word of banned.toml, three different lines and
  none shared between cards). disable.toml's `cards` turns a card off. A card's `match` is a lead until S1 verifies it
  (O162).
- **The six cards and the fallback** (content/eldenring/archetypes/): our own words, 243 seed lines, every range
  unverified, `scripted = "unknown"`, no lexicon. Until S1, every hostile humanoid is the fallback card.
- **types.toml** (`npc_types.hpp`): kinds, types, tags and `match` (speech.toml's keys, a card, or a kind rule in code),
  the shipped allowances per kind or type, `[[boss]]` and `[[named]]` (S3's `scripted` alone); `allowed()` resolves
  profile slot > named slot > type > live kind > kind > shipped default, `reactions` per id, `unknown` locked, `actions`
  and `gestures` never on.
- **The checks record** (`checks.hpp`; WHY§689, for v0.4 WHY§752): `checks/<build>.toml`, S3's observer and detectors,
  S7's reads, S8's statuses and sleep signals, the concealment reads and S1's invader and spirit-summon signals;
  verified with evidence, a `ci:` item holding in the Eval realm alone; unknown means held. The shipped record for
  2.7.2.0 WW holds nothing yet.
- **Resolution** (`who.hpp`): persona row, entity id, (a character binding: slice 6), a card's verified match, the
  fallback for a hostile humanoid, else nothing; then speech.toml, then the built-in rules (a) to (e), and (f) as
  `may_bind_character`; `Resolved` carries the voice, the hint, the path, the rule and the allowance slots, and
  `perceivable` and `brief`, by which block 9's line on who stands near (here.hpp) leaves out whoever may not be
  perceived and names whoever is no persona and no card ("a troll"). `IdCache`: 256 entries, LRU, keyed by row, entity,
  model, `chr_type`, the bar and its name id, the hostile bit for humanoid models and the content's generation; cleared
  on loading, at the title, at every load and when the game build changes.
- **The core**: `Core::load_content` builds the identity after the knowledge (its errors refuse the pack);
  `AugurView::classify` gives `Card` with its variant, a persona's chat off where speech.toml or a built-in rule takes
  its voice; `persona_may_perceive` reads the persona's speech.toml entry, and a card is never in an audience.
  `Core::set_game_build` chooses the checks record (the DLL gives it from slice 3). `settings.toml`'s `pacing`,
  `reactions`, `autonomy`, `pools` and `allow` reach the core in `Behaviour` (behaviour.hpp), within their bounds;
  `reactions.news.cooldown_s` is the news cue's cooldown (O30), no longer a constant.

## The scheduler and barks from seeds (v0.4 slice 2; NPC §9.1–§9.6, DESIGN §9.4; O31, O44, O158)

Every line an NPC starts itself goes through one scheduler (`src/schedule/`), built offline: every line stays silent
behind its in-game check, as the shipped checks record holds nothing.

- **The pacing core** (`schedule.hpp`): the classes `Combat` (P2), `Ambient` (P3) and `Autonomous` (P4); admission
  steps 1 to 6 (expiry, the epoch and the gates; the merge per group and speaker; the gap, the group gap, the rolling
  window and the cooldown keys; one admitted per step, the highest class first; one request waiting per class); the
  reservation rule for live calls (a slot and the key held while a call is out, the gap again at display); `player_fell`
  exempt from the gaps and the cap. Pacing values are play time, deadlines mono time. Generic keys clear on rest,
  death and loading.
- **The triggers** (`triggers.hpp`; content/eldenring/barks/triggers.toml): each row's catalogue id, the Augur kind it
  is on, its boolean `match` fields, speaker rule, scope, priority, expiry, class and line source, checked at load
  against Augur's registry (the kind in the catalogue and no reserved seam, each `match` a boolean payload field, the
  rule one the kind can answer); cooldowns and switches stay the player's `reactions`. FoeKilled's rows wait for S7.
- **The gates and the speaker rules** (`bark_world.hpp`): a `BarkWorld` the core builds from Augur's world and who.hpp
  on every step, and `gate()`, the first gate that holds a line, at request and at display: the scripted-line rule
  (20 m, and before S3 the 15 m rule and no persona line), the speaker's own scripted gate, S8's calm gate, the boss
  fight's, the concealed gate (never concealed until its reads exist), the world's (loading, HUD, banner, epoch, a
  conversation and its 3 s), the speaker's (alive, awake, a voice, allowed), the fight's range and an idle remark's
  ring. Each reads the checks record: unknown means held. The speaker rules of NPC §9.2, ties within 2 m to the one on
  screen, then the lower handle. Augur's squads, AllyDied's side and the stance's `ally` are by card (NPC §9.3).
- **Serving** (`serving.hpp`): NPC §9.5's `pick_line`: generated lines (the pools' cache, below), then seeds; never the
  key's ring of 6, the speaker's set or the squad's last line; then the ring's oldest the speaker has not said; then the
  speaker's least recently said (O31). The rng is BLAKE3 over the event, the speaker, the journey and a seed root (0 in
  game). Rings, sets and squads' last lines live in RAM and clear on loading.
- **The scheduler** (`barks.hpp`): each event against the triggers, the speaker by its rule among those the gates and
  the pacer's key and group let speak, a request, one admission a step, the line picked, a `BarkView` in
  `UiModel::barks` (deadline, epoch, the label's hold); `UiEvent::BarkShown` makes a K `NpcSaid` (6 s; `motive` the
  catalogue's id; never stored), `BarkDropped` lets it go. Lines not yet shown meet the gates again each step; shown
  ones only the interrupts (epoch, native talk within 20 m, loading, a conversation, a fight near an ambient line), and
  go after the feed's 4 s. Pool-only triggers speak only once their key holds a generated line. `Core` steps it after
  the conversation, builds its world from Augur's and who.hpp, gives the NpcSaid its id and audience, and lists its
  notes in `Outputs::barks`.
- **For the surfaces** (v0.4 slice 3): a line's surface is Label (a label with its feed line, where the overlay has
  the camera) unless `features.labels` is off, then Feed; its name is a persona's, or a card's `label_fallback` until
  the runtime NpcName reaches the core (the feed and the chevron show it; an on-screen label never does). After each
  step the core asks the render feed for the heads of a talk's partner, of the page's speaker (`PageView::body`, empty
  for a companion with no body) and of the model's Label lines' speakers (`SetTracked`, each once, at most eight,
  whenever they change, and `SetTracked{}` once none is left; none at all with `features.labels` off). The overlay's side is en-overlay's
  `barks.hpp`.
- **Bark pools' lines** (S13.2.a slice 9 part b; NPC §9.5; `pool_path.hpp`). `PoolCache` holds a card variant's
  generated lines by pool key (`{card}@{hash}/{variant}/{trigger}/{ctx}`), at most 16 a key, oldest first, each
  `LineRef` marked generated with `pool_line_id` (FNV-1a over `pool/<row id>`). The scheduler reads it for a `pool` or
  `pool_then_seed` trigger of a card, before the seeds: the exact key, or for `idle` the first of `{r}:{t}:{w}`,
  `{r}:{t}:-` and `{r}:-:-` that holds lines, served under that key. `PoolPath` asks T9 for them once the shell says it
  holds the pools file (`CoreInput::Account`'s `pools`): at each content load it empties the cache and retires every
  card's lines of another hash (`PoolRetire`), and the first time a card variant is in the bark world in a session it
  reads the variant (`PoolQuery`, answered `PoolRows`). Its requests have their own sequence numbers (`kPoolSeq` up),
  and `Core::on_store` routes their answers to it first. `PoolsOff`, or `Failed` with `NotOpen` or `TooNew`, turns the
  pools off for the session and drops what waits: seeds serve. The eval gives no `pools`, so it serves seeds alone.
- **Bark pools' job** (S13.2.a slice 9 part c; NPC §9.5; `pool_path.hpp`, `bark_pool.hpp`). `PoolPath::step` fills the
  keys of the variants T9 has answered for, one job at a time, after 60 s of calm (`Core::run_pools`: in the world,
  the AI allowed and not paused, nobody engaged, no boss bars; no journey needed, the pools are every journey's), at
  most `pools.max_jobs_per_session` a session (0 is off). A variant's keys are its card's `pool` and `pool_then_seed`
  triggers in triggers.toml's order: `vs:tarnished`, then `vs:other` where the trigger's event can set two others
  against each other (`meets_others`), and `idle`'s key where the Tarnished is (`idle_ctx`) for a card with ambient
  lines; a card that may not speak asks for none. A key is wanted with no state, or `pending`, or `failed` past its
  wait (the store's `next_try_at` less its `now_ms`, counted from the read). The call is `bark_pool`'s, Background,
  `pool_messages` with the key's latest lines and `pool_schema()`, from `kPoolRequests` (2^51) up, which
  `Core::step` routes to `PoolPath::on_llm` before the memory job's. A reply that `parse_pool_reply` reads and
  `validate_pool_batch` passes (8 or more lines, at the Faithful level) goes into the file (`PoolPut`, each line with
  its `normalised_line`, the answering model as its fingerprint) and the variant is read again, so serving has it at
  once; otherwise the job is tried once more 5 s later, at a calm step, with `pool_reminder`'s line on what the batch
  missed (none after a provider's failure), and a second failure writes the key `failed` (`timed out`, `refused`,
  `failed`, `unreadable` or `too few`) with an hour's wait. A content load, or the pools going off, drops the job; its
  late reply finds none. The prompt holds the Lore session's sheet G1: a status key's moment in NPC §7.5's own nouns
  (`PoolKey::status`), the foe named as the Tarnished in every moment with that opponent, an answer's moment in words,
  every foe met for the first time, anyone else as they or them, and about half the lines on a given hour or sky; a
  frostbite key's lines may say "frost" and "frosty". Part (d): while a conversation is open on a local model
  (`NetHealth::dialogue_local`, the DLL's word) no job starts and a running one is cancelled and given back
  (`PoolPath::yield`); each call is a row of the Requests page (`CallNote::Batch`, the card's label as its speaker),
  read pool filled when its lines went in (`Filled`) and not shown when they were refused (`Withheld` by request).
  An answer to an idle mutter is a mutter's (the Lore session's e231).
- **Write lines now and the Combat lines card** (part d2; PAGES §4.6.2; `pool_path.hpp`, en-proto's `pools.hpp`).
  `CoreInput::Prebake` (the pages' `pools.prebake`, refused while `pools.max_jobs_per_session` is 0, AI is paused or no
  content is loaded) has `PoolPath::prebake` read every variant of each card that may speak, met or not, and fill
  their wanted keys one batch at a time at rest (`PoolJobInput::rest`: the title, or the world's calm without its
  minute's hold), its batches counted apart (`prebake_jobs`), outside the session's cap; it ends when nothing it read
  is wanted, or at a content load, the cap set to 0 or the pools going off. `Core::pools_view` is the card's
  projection: its `PoolState`, the first that holds in `run_pools`' order (Closed, Unavailable, Off, Preparing,
  Paused, Held, Talk, Fight, Prebake, Ready, Spent, Away, Calming), the session's batches, and a row per card that
  may speak with its moments and lines as read this session (`PoolCache::counts`), never a line.
- **Idle remarks** (the Ambient class; O14, O44): Augur's `idle_near` rule (content/eldenring/augur/ambient.toml)
  makes a card's `IdleNear` once every 30 s in its phase second, while it is unengaged, on screen and 8 to 30 m away;
  the `idle` trigger's gates hold it to `range.hear_m`, to the card's `ambient`, to no engaged hostile within 25 m and,
  as every calm line of a card, to S8's sleep signal for its kind read awake. The shipped record verifies none, so in
  game no idle remark plays; the seeds' `idle` lines serve it (the fallback card has none).
- **The next speaker** (S13.2.h; NPC §9.2, O97; `next_speaker.hpp`, task `next_speaker`, template
  `prompts/decisions/10_next_speaker.j2`). When two or more personas would greet the Tarnished at one step (each edge's
  first motive that every check admits, nothing reserved yet), no quest business is among them, the speech level is L3
  and the `decisions` slot has a model, the own lines ask a decision call instead of greeting the nearest. The options
  are the greeters, at most 11, labelled A, B and on by distance, each a pair with the Tarnished, its `public.summary`
  at its stage and what stirs it as quoted data, and silence (`none`); the moment is the motive's own line. The rule is
  the nearest: at the bound, counted from the call, it greets as before. A pick runs the picked one's request through
  the usual checks; silence, or a pick the checks no longer admit, is a `Dropped` note (`decided:silence`,
  `decided:held`) and reserves nothing. A new epoch or an open conversation cancels it with no line. Each call is a
  `CallNote::Decision`, and its end, in time or late, goes to the store's `decisions` table as the addressee's does.
- **What was just seen** (S13.2.n; MEM §1.4, `witnessed.hpp`). Block 9's "Just now:" line holds, beside what was
  heard, what the persona saw in the last 120 s: a blow, a fight begun or left, a kill, a fall, the steed, a great
  foe's fall, at most three in all, the newest first. A line past 10 s stands in the past, after "a moment ago"; the
  kills of one stretch are one line; one no name is held for has a form without a name, or no line. It goes only to a
  persona in the event's frozen audience that saw it. One who cannot see (`[awareness] sight = false`,
  `Persona::sees`) has one line at most, of what is heard of a fight, never who; and no prompt of theirs says how the
  Tarnished looks.
- **Remarks on a deed** (`saw_kill`, `saw_victory`): a kill, or a great foe's fall, may move the personas that saw it
  to a line of their own, to nobody: the nearest, or the next speaker's call where two or more may speak. Never one
  engaged now, nor for a kill one that fought in the last 30 s. A deed is put once, for 8 s (a victory for 20 s, past
  its banner), and has no seed.
- **The game speaks first** (S13.2.q; DESIGN §8.9 rule 2, `approach.hpp`). A calm line of a persona's own is asked for
  as before, but shown only once the game has had its chance at this visit: the Tarnished has been with them (within
  `range.talk_m`, until 4 m beyond it) for 5 s with nothing of the game's own said, or the game's own line for them has
  ended, and the 3 s after it have passed. A new stage or a loading screen begins the visit anew. A stage's `approach`
  shortens that where it is written: `none` waits for nothing, `native` for the game's line alone. Until then the line
  waits, `Held::GameFirst`, and goes stale as any prepared line does; a line of the game's that begins over ours takes
  ours down at once.

## The companions with no body (O242; docs/proposals/0016-companions-without-a-body.md; `companions.hpp`)

A persona's file may hold a `[presence]`: `by` (`grace`, beside a lit site of grace, or `tarnished`, wherever the
Tarnished goes), the `stages` it is there at (each of its own, never the base one; each counts as showing, so that it
waits for its flags) and the regions it is `not_in`. No id stands in the code.

- **Where they are.** At each snapshot, once the flags are read, `Core::follow_companions` lists who travels along and
  puts them among the snapshot's characters under a handle no game object can have (`companion_handle`): at the nearest
  lit grace (`Place::grace`, within 40 m) or where the Tarnished stands. Range, talk, hearing and memory read them as
  they read anyone. None is there with its switch off (`features.at_graces`, `features.in_doll`), nor beside a body of
  its own. Nothing of the game's is read as theirs: no sighting, no name by a row, no fight, no picture, no head to
  follow.
- **Who hears whom.** What a companion says, and what is said to it, reaches it and the Tarnished alone. It hears those
  near it. A deed the Tarnished sees and a place they reach are witnessed by whoever travels along, near a grace or not;
  the memory keeper is told of a place by its region, one line each.
- **The talk key.** A person first; then the one at a grace, by the same cone and ring; then the call-out; and last, with
  nobody near, the one who travels along, who has no hint.
- **Their own lines** go to the Tarnished on a page of the lower third, never to a label, and only when no person has a
  line of their own in the same step. They greet and answer nobody, and nobody greets or answers them. The one who travels
  along has two motives more, by the Autonomy switch and its period: `new_land` (a region new to the journey, but for the
  first one read in it) and `talk_ended` (a talk of ours with someone else, whose last two lines stand in block 9).

**Visits** (O245; proposal 0016 §12; `visits.hpp`). Before one who travels along does so, `[presence.visits]` lets it come
now and then of its own accord: at its own `stages` (none of the rule's), out of its `not_in` regions, and with a `where`,
the whole sentence that block 7 says in place of the stage's. Each `[[presence.visits.moment]]` is one thing that brings
it: `on` a stage of the `world` just reached (`is`), a `land` new to the journey ("{}" in its words is the land's name), a
great `foe` brought down, or a long `quiet`; its `words` are the line's whole task, told to it as "you".

- **When.** `Core::follow_visits` steps `VisitRun` at each snapshot. It comes where a line could be said now (a model
  answers, no talk, no fight, no banner, the HUD shown), 10 autonomy periods of play after the two last spoke, or 20 for a
  quiet stretch; a moment waits 120 s for that. It stays away with `features.in_doll`, `features.speak_up` or
  `autonomy.enabled` off, beside a body of its own, where the region can't be read, after an attack on it until the two
  have spoken since or a later stage has begun, and while a later stage at which it neither visits nor travels along can't
  be read: it may be asleep, or have sent them away.
- **Its line** is the scheduler's own (`visit`, `barks/triggers.toml`) under every gate and gap a line said unasked has.
  Nobody can tell that it is there before that: no hint, and the talk key passes it by. With no line in 45 s it was never
  there. The line stands in the strip of the history, with its portrait, and the key answers it for as long as it stays.
- **It stays** two minutes from its line, or for the talk that line opens, and goes with a fight, another talk, a load, or
  a Forget of it.

## Tests

`en_core_tests` (doctest), on Linux with GCC and Clang and under Wine: the predicate's every clause alone, values not
read, the title clause; the hold of exactly 5,000 ms at 4 Hz, a gap of 1,000 ms (none) and 1,001 ms (the hold again),
a clock that goes back, a `gap` snapshot, the session failing for good; boot to the title, the title's gate (open,
`ai_allowed`, still Dormant); each condition of a playthrough's start alone (no identity, phase B, the play time not
rising, another slot, a slot past 9, an empty name); co-op closing the gate at once with the badge and one
`SetTracked{}`, the badge kept through the 5 s wait; each sign of a loading screen, the counter held over two
snapshots, the same character back, another character (Loading → Playthrough), a loading screen with no new identity;
the title ending a playthrough; very late loads in the world and during a loading screen; T1's banners and their texts;
optional and structural trips; the session's trip; C2's messages rebuilt from health; a later anti-cheat hit; a null
snapshot and a tick. And Augur's wiring (`test_augur_wiring.cpp`): the built-in set loads, the slice's changes reach
Augur on the same step, every subject is Mute or Player, v0.1's predicates and their refusals, and a failed reload.
The first conversation's part 0: with no content loaded, every new input kind but the model client's health in place of
a tick leaves a whole session as it was, with a closed box and no request, and the health moves the ladder to L3 and L4
and back (`test_inputs.cpp`); and each stub does what `stubs.hpp` says, the dialogue request carries the two stop
sequences and a conversation with no world never opens (`test_interfaces.cpp`). Part B: the content's loading, the
overrides and the resolved record (exactly `kRecordFields`, the stage's inheritance applied), and its errors
(`tests/content/`); the pack's speech: the shipped prompts and lexicon loading with it, a pack whose prompts or lexicon
fail refused with the old content kept, and block 2's content lint, an error for shipped and test content and a
warning for the player's own (`tests/content/test_speech_content.cpp`); the fixture flag states and the truth tables'
shape, and T2: known(P) equal to them for both personas at the eight states (`tests/content/test_fixtures.cpp`); identity, the game's
realm refusing the test persona, and the active stage (`tests/identity/`); and the conversation on a simulated clock
(`tests/conversation/`, over `rig.hpp`): every §6.1 transition and timer, queue-don't-cancel, the cut-off, the endings,
danger and the draft, commit on display with its grace and a late skip, each clause of the gates alone, the target
order, the observer, the refusals, no request while gated (C4) and the cancels, the toasts' policy, and a whole
session through the core into its log. Parts A and B joined (`tests/conversation/test_core_speech.cpp`), on the core's
own speech: reasoning, a stage direction and the speaker's name taken out before a reply shows; a banned word
regenerating once with block 11's reminder, then deflecting; the pager's cap filling a reply and cancelling the
stream; a tic spent in one reply noted in the next prompt. Quest and world awareness (`tests/knowledge/`): the shipped
world files and their leads, nothing holding before a frame, the pilot's block 5b at `after_radahn` as NPC §3.6 renders
it and at `erdtree_burned` with a line offered, strict mode and MEM §7.4, the predicates' values and load errors, the
howl stage, Tanith's track, the watch list and a frame (a `ci:` record in the eval's realm alone), T5's byte stability
over the eight states, the developer-label firewall (no alias and no four-word run of a note in the pilot's prompts),
the "you, now" bands and the behaviour bounds, and through the core: the watch list sent once, a frame grounding the
pilot's prompt, a bloodied pilot, self-awareness and chat switched off. The first conversation's polish (WHY§432, §442,
§461, §474; S11.3.g): no second Esc, and a box opened again while its reply paces; a queued line sent when the stream ends with a
one-page reply's page up, before or after it showed, and after a later page sealed while streaming; the refusal's and
not-now's words, an id GraceUI would not give never repeated; `runes_held` in v0.1's predicates and `runes >= n`
refused there, a stage on it Unknown in the directory (`tests/identity/`); and disable.toml
(`tests/content/test_disable.cpp`): a persona off in the pack, the index and the core, the warnings that never quote an
id, and a file of the wrong shape refusing the pack with the old content kept; Content packs' projection
(`tests/content/test_view.cpp`): the realm's cast whatever the overrides hold, warnings by line, a layer refused alone,
a refused load's file and line with the rest waiting and the earlier content's turned-off list kept, a refused file of
the player's own whose version before stays (`content_again.hpp`, `tests/content/test_again.cpp`), the errors of no
file of the folder and an unfit path on a row of their own, what the shell left out, the reloads' cap, and no value of
a file anywhere in it. The model calls' record and Pause AI (`tests/conversation/test_calls.cpp`): the ring's 20 and
200 newest first, a row made at its end in its place, every purpose and outcome in PAGES' words, a reply waiting then
shown with its displayed text alone, not shown turning shown, each failure counted while it stands, a fallback model,
a regeneration's row with its attempts and tokens summed, a deflection not shown, the self-test, the model lists and a
draft answered, PV4 and PV5 (no unshown answer, prompt, key, address or path in a row), the text's cut, the usage and
the hour, a withdrawn request; the traces (a reply's queue, first token, first page shown, total and verdict and no
text, only lines traced, a line with no page unshown until a late page, a deflection's page its first, a regeneration's
queue its first request's, a withdrawn line's trace gone, the session's percentiles and the rows the view keeps, never
pushed out by other calls); through the core, a reply's row with the speaker as shown, the banned word's
regeneration and deflection, and Pause AI: L2 with the box closed and nothing sent, the ladder's return to L4 or L3 or
L2, a regeneration refused while paused, and a pause before T1 is ready and at L1.
Memory (`tests/memory/`): each fact's rule, meetings merged within 10 min,
`world_seen`'s certainties and `world_cued`, and the live fold equal to the recomputation over 20 seeded runs of
random events (`test_facts.cpp`); and the core against en-store's StoreCore on a temporary folder
(`test_store_path.cpp`, the one place en-core's tests link en-store): the key, the world waiting for Opened, a whole
conversation in the file with the core's own end word and the meeting folded, the 250 ms coalescing and speech taking
the queue with it, a lock at open retried three times then memory off with its toast, the choice holding named chat and
the writes until Forget trims and lifts them, memory off and no account opening nothing, a tripped store, and
StageChanged's and JourneyChanged's stored forms; block 8 (`test_block8.cpp`): the journal's form and the protected
keepsake, MEM §4.3's example word for word on the shipped templates, the facts' words, the cap's trim order, block 6
(a)'s header, and T5 (every system part the same with block 8 or without). News (`tests/knowledge/test_news.cpp`):
T12, the cue equal to `tests/knowledge/cues.toml` at every row for the pilot and the CI fixture persona `test_stake`
(`tests/fixtures/personas/`); T4's since-line for the pilot's three transitions; and W5's and W7's cue clauses, each
with a failing fixture. The memory job (`tests/memory/test_memory_job.cpp`): the relative time's words, the input
assembled and the checks offered, the six prompt parts on the shipped templates and the schema, and the reply's
validation step by step, each with a fixture that just fails it. The lived layer (`tests/memory/test_lived.cpp`): the
due count, the record's form, its prompt on the shipped templates, each rule of MEM §13.5 with a fixture that just
fails it, and block 8's lines within 100 tokens.
