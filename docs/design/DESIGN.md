# EldenNet v1: master design

> **Status:** the single source of truth for EldenNet v1, 2026-11-06, re-based on C++ on 2026-11-16 (O60, O84;
> roadmap S8.1.e). It supersedes the proposals and the judges' scorecards in [process/](process/) wherever they
> disagree. **Target:** ELDEN RING PC/Steam, App 1.17.2, exe 2.7.2.0 (WW) and 2.7.2.1 (JP), offline only.
> **Built from:** [P1 lean monolith](process/P1-lean-monolith.md) as the base, with grafts from
> [P2](process/P2-split-brain.md) and [P3](process/P3-experience-first.md) picked by the judges
> ([J1](process/J1-stability-feasibility.md), [J2](process/J2-minimalism-delivery.md),
> [J3](process/J3-experience-ai-quality.md)). It also applies the **owner decisions of 2026-11-06** (recorded in
> CLAUDE.md): no me3, no fromsoftware-rs, our own event engine; and later that day, every recommended default then in
> §19 (O1–O24) accepted, and hudhook pinned at exactly 0.9.3 (O25; Dear ImGui and MinHook, pinned, in its place since
> 2026-11-16). All three proposals assumed me3 (loader, `start_online`, `disable_arxan`, `savefile`) and a vendored
> fromsoftware-rs (J1 §4.1, J2 §2). Every such assumption is replaced in §3–§4.
> **Citations:** `ER0n §x` and `SN0n §x` are research notes; `P1 §x` and `J2 G9` point into the process records. LIKELY and SPECULATION keep the research's evidence labels. **RE-needed** facts are settled by the spikes in §16 before code depends on them.
> **Licence hygiene:** SkyrimNet's author, Min, has approved EldenNet building on SkyrimNet (the owner's decision, 2026-11-07: CLAUDE.md, Licences), so its engine and content may be used and adapted, credited as Min wishes; this design was written before that, from SkyrimNet's ideas and published numbers only (SN00 §7). All example content is original. No FromSoftware text or assets ship; game text is read at runtime from the player's install.
> **Detail documents:** [architecture.md](architecture.md) expands §2–§6, §11, §14 and §15. [npcs-and-dialogue.md](npcs-and-dialogue.md) expands §7–§9 and §12. [memory-and-knowledge.md](memory-and-knowledge.md) expands §10. The adversarial review, with what it changed and what is still open, is [process/review.md](process/review.md).
> [pages.md](pages.md) (PAGES) holds EldenNet's menu and dashboard pages, moved from GraceUI's design by its G20 (a) on
> 2026-11-16 (§12).
> **How to read it:** §0 is the whole design on one page and §1 the scope and success criteria. Then read the section for your area: start-up and safety §2–§3, game access §4–§5, the event engine §6, NPCs and speech §7–§9, memory §10, LLM and presentation §11–§12. §16 is the delivery plan and §19 indexes the owner's decisions and any question still open, each recorded in full in [docs/DECISIONS.md](../DECISIONS.md). Where a detail document and this one disagree, this one wins.

---

## 0. Design at a glance

```mermaid
flowchart LR
  LCH["EldenNet.exe, the launcher<br/>(or the player's own loader)"] -->|"start suspended, no EAC,<br/>LoadLibraryW"| INIT
  subgraph GP["eldenring.exe (offline)"]
    INIT["eldennet.dll<br/>DllMain → init thread:<br/>gate, readiness, discovery, self-tests"]
    subgraph GT["Game thread"]
      TASK["GAL task (ChrIns_PostPhysics)<br/>4 Hz WorldSnapshot · flags every 4th<br/>render feed while labels show"]
    end
    subgraph CORE["Core thread: pure step(input, now)"]
      AUG["Augur event engine<br/>sources → rules → typed events"]
      SUBS["subscribers in fixed order:<br/>facts · log · conversation · barks · memory · UI"]
    end
    NET["net (en-llm's own threads)"]
    STO["store (SQLite WAL)"]
    OVL["display layer: panels, notices, F11"]
    GUI["GraceUI host (graceui.dll): the one overlay,<br/>input hooks, menu, browser view"]
  end
  INIT --> TASK
  TASK -->|"snapshot, latest wins"| AUG --> SUBS
  SUBS <--> NET <-->|"OpenAI-compatible SSE"| LLM["cloud or local endpoint"]
  SUBS <--> STO
  SUBS -->|"UiModel"| OVL
  OVL -->|"UiEvent"| SUBS
  TASK -->|"render feed"| OVL
  OVL <-->|"C ABI: panels, notices, input, page data"| GUI
```

1. **One loader-agnostic DLL plus our own small launcher.** No me3 code, APIs or features. A player may also list the DLL as a native in their own me3 profile (§3).
2. **Our own Game Access Layer (GAL).** The version gate runs first. Discovery needs 5 AOB items and 11 FD4 singletons. Layouts are per-build data, confirmed by self-tests. Every read is an SEH-guarded copy, and every read group has a breaker (§4).
3. **Zero game writes and zero game-code hooks.** No game function is called after task registration. In v1 the only hooks in the process are GraceUI's, in system DLLs (DXGI/D3D12, the window procedure, DirectInput, XInput); EldenNet itself hooks nothing and draws through GraceUI's C ABI (GraceUI G15, O25), so no Arxan neutralisation is needed. A later hook of EldenNet's own, never on a function GraceUI hooks, needs its spike and the owner's approval (O65, R12). A blocking spike confirms this (§3.5).
4. **One game-thread task:** a time-based 4 Hz snapshot, flags on every 4th snapshot (1 Hz), and a per-frame render feed only while labels show (§5).
5. **Augur, the event engine, inside the pure core.** Sources feed declarative rules (debounce, hysteresis, cooldown, confidence, dedup and merge, TTL). The rules emit typed events with a frozen audience onto an ordered, synchronous bus. Golden replay tests guard it (§6).
6. **Profiles at three depths:** *personas* (a bio with a verified stage track) for questline NPCs and named services,
   *character profiles* (a bio) for every other named NPC and every named boss, and *archetype cards* (kind profiles)
   for generic humanoids. A bio has five layers: what a first meeting shows, later truths revealed by verified stages,
   a companion layer for fighting beside the Tarnished, a lived layer per journey, and the Tarnished's own, an optional
   bio the player writes (O46). v1.0 ships one for every named NPC and named boss of the base game, matched to the
   speaker by ID, and every NPC with a profile can hold a conversation and keeps memories (O43, O45, §7.8). Each carries
   the subjects its NPC likes to talk about, and the player can add instructions to any of them or write a character
   profile of their own for any named NPC, boss or invader they have met (O43). Anything unresolved or unbound is mute
   (§7, §7.7).
7. **Conversation:** a hotkey and a talk hint, safe-context gating with no world freeze, input blocking with hard release rules, a cache-ordered original prompt, paced pages, and commit only once a line is shown (§8).
8. **Own-initiative lines:** NPCs start lines themselves for a motive (a fight, an idle remark, a greeting, quest business, news, an NPC-to-NPC answer, a status effect, an autonomy tick). Each motive is an event type with a player setting and a cooldown, per-type allowances say who may act on it, and pacing (a gap, a window, a cooldown per type) is the only limit (O31, O39). Authored seeds give generics and fighting personas a floor that needs no network, background pools extend them, and live calls serve calm persona lines, autonomy and call-outs; an autonomy call offers the NPC one of the subjects it likes to talk about (§9.8). The bottom feed comes first, then floating labels (§9).
9. **Memory:** an event log with audiences, game facts, claims, and a per-NPC journal (≤ 120-word summary plus ≤ 8
   keepsakes), sent whole. No retrieval in v1. Every NPC with a profile remembers the Tarnished and the other NPCs it
   deals with (O45): each profiled witness writes its own memory of a scene, and each speaking NPC keeps a lived layer
   per journey, changed only as its memories justify (O46). Personas also know where their own road stands and the
   affairs tied to them, and every profiled NPC the state of the land as its ground and the sky show it, derived from
   verified flags on every flag frame and told in a cached "As things stand now" block (§7.8, §10, §10.6).
10. **Spoilers by grounding alone, gated by event flags.** The playthrough state is the one mechanism: every prompt and
    every background job says what the NPC knows at its stage, what it is doing and its own part in its quest, and
    nothing more. A flag with no id yet can hide content but never unlock it (O209), and a few test questions per character check
    what the model already knows of the game (§10.4, O36, O86).
11. **Persistence:** one SQLite file per playthrough, keyed by SteamID, slot and character fingerprint, partitioned by journey. Playtime is the rollback clock. The `.sl2` is never touched, and the launcher keeps save backups (§3.6, §10.5).
12. **One OpenAI-compatible streaming client** with 7 job slots, each with budgets, timeouts and fallbacks, and decision
    calls on its `decisions` slot: code gathers the records and builds the options, and the model picks (ARCH §11.8),
    over chat completions or, on a provider set to it, System One (O96).
    Cloud and local presets are data (§11).
13. **Offline and multiplayer gating in our own code.** EldenNet is active only for a solo host in their own world with no anti-cheat present; otherwise it is dormant (§3.4).
14. **Text first.** Voices (TTS) are in as a try-out since O260 (2026-12-25), over the text and never in its way; STT comes in v1.5 behind its seam. The action seams are frozen and empty; the action and gesture allowances show as later-version seams (§13, O41).
15. **Spikes first, then chat with one pilot persona before barks.** v1.0 ships 6 personas, 6 cards plus the fallback,
    and a bio for every named NPC and named boss of the base game, about 140 named profiles, the six personas included;
    the DLC's follow in v1.1 (O46; §7.8, §16).

---

## 1. Goals, scope and success criteria

### 1.1 Goals

| # | Goal | v1 meaning |
|---|---|---|
| G1 | **Stable** | Never crashes, hangs, slows or corrupts the game or a save. Fails closed on unknown builds, in multiplayer and when a self-test fails |
| G2 | **Important NPCs feel like themselves** | Free-form typed chat with every NPC that has a profile (O45). Each has its own register, flag-gated knowledge and continuity across visits; personas add their own story's stages |
| G3 | **Generic NPCs feel alive** | They know what they are, where they are and what the fight is doing. They say short, timely lines, and answer one call-out with one line |
| G4 | **Dialogue only** | No NPC action and no game write. NPCs never promise or claim to act |
| G5 | **Drop-in and self-contained** | No data edits. No me3 or fromsoftware-rs dependency. Coexists with Reforged, Convergence, randomizers, Seamless Co-op (ERSC) and me3's mod host. Beside Seamless Co-op it only stays off and does no harm (O230, 2026-12-22) |
| G6 | **Clean seams** | Later features plug in without moving existing code (§13) |

### 1.2 v1 scope

| Area | In v1 | Deferred | Never |
|---|---|---|---|
| Loading | Own launcher; loader-agnostic DLL; documented use as a player-configured me3 native | Proxy-DLL install | Any me3 code, API or reliance on its behaviour; posting in me3's spaces |
| Game access | Reads, task registration, SEH-guarded copies | Hook-based event sources; probation mode for unknown builds | Code patching in v1; LLM-chosen flag writes |
| NPCs | 6 personas, 6 cards plus a fallback card; our own character profile, holding a bio in five layers (O46), for every named NPC and named boss of the base game, each able to converse and remember (O43, O45, §7.8); the player's own instructions on any profile, character profiles of their own for any named NPC, boss or invader they have met, and a bio of the Tarnished (§7.7); everything else mute; an NPC-type page with allowances per type and per named slot (§7.6) | The DLC's roster (v1.1, O46); Ranni's stage track; a merchant card; Melina's persona (O63); creature voices told in words; followers, on the companion layer every bio carries (after v1.0, O85) | Shipping or uploading game audio, voice samples or voice models (O62) |
| Conversation | Typed one-to-one chat with every NPC that has a profile, when conversable (O45), each line answered by the one it addresses, which a decision picks when two or more may answer (§8.1; O97); Steam floating keyboard if S4 passes; personas speak up unasked: greetings, quest business, news on a greeting (§8.9), and other profiled NPCs greet, remark and answer within pacing (§7.8) | Pad intent list (v1.1), STT (v1.5), `@name` addressing | Any online use |
| Barks | Combat lines for every combatant, either side (boss fights as S3 allows), status reactions in words (after S8), sparse idle lines, NPC-to-NPC exchanges, autonomy on subjects each NPC likes, seeds plus pools, one-line call-out replies; pacing only (O31) | Live combat lines, taunt key, user triggers, NPC acts (O41), a director that breaks silences (§13) | — |
| Memory | Event log, facts, claims and a journal for every profiled NPC, with memories of the Tarnished and of other NPCs (O45), each witness writing its own; a lived layer per journey for every NPC that speaks (O46); rollback, NG+ partition; quest and world awareness from verified flags (§10.6) | Scene memories, FTS or vector recall and its recall gate (§10.1), diaries; news that travels with play time; shared circles of acquaintance; what the design of our own engine settles (O84, §7.8) | Telemetry upload |
| Presentation | Text panels and notices drawn through GraceUI's overlay (GraceUI G15) | Voices in the cast's own, made from the player's install on the player's PC (O62; a try-out since O260, with the recordings listed and chosen on Voice › Voice samples, O270); native subtitles and mouth movement (v2) | Shipping game fonts, text or audio |
| ML | Out of process, over HTTP | Bundled out-of-process TTS binaries | LLM, TTS or STT inside the game process |

### 1.3 Success criteria ("minimal and stable", measured)

| ID | Criterion | v1.0 target |
|---|---|---|
| C1 | Crash safety | 0 EldenNet-caused crashes or hangs in a 30 h soak on 3 machines (one Proton, one HDR, and one more; it was to be one with ERSC, but beside a co-op mod EldenNet stays off since O230, so a soak there would prove only that), plus 20 forced fail-closed launches (unknown build, missing pattern, injected faults) (J2 #16) |
| C2 | Unknown build | 100% banner mode: zero tasks registered, zero game-object reads (read counters) |
| C3 | Game-thread cost | Task mean ≤ 0.15 ms, p99 ≤ 0.5 ms at 32 characters. Render feed ≤ 0.03 ms. EldenNet's panels ≤ 0.3 ms per frame, its `on_present` callback within GraceUI's 0.5 ms p99 per mod (GraceUI D71). ≤ 1 FPS loss at the 60 FPS cap |
| C4 | Multiplayer | Dormant within one snapshot (≤ 250 ms). 0 LLM requests while the gate is false |
| C5 | Dialogue latency | First page p50 ≤ 1.6 s and p90 ≤ 3.0 s (cloud preset); p50 ≤ 2.5 s (12 GB local preset) |
| C6 | Barks | 100% shown before expiry. ≥ 95% within 2 s of the game change (0.5 s until O262: a line is asked for as it happens now, and has a second and a half; WHY§1873). At default pacing (O31): combat lines ≥ 2.5 s apart and ≤ 6 per rolling minute (the death gloat aside), one fighting group never twice within 8 s, ≤ 2 labels visible; the camp of five gives 2–4 lines per fight |
| C7 | Output hygiene | 0 displayed strings with markup, reasoning, trailer text or over the byte cap (fuzz and replay scans) |
| C8 | Silence | 0 lines from dead, asleep, muted or voiceless characters (asleep in a fight: measured from S8 on), or from a type whose allowance is off; 0 conversation lines from hostile personas or characters; 0 lines over native talk, a scripted line or a banner; in boss fights, 0 lines from kinds whose scripted-line detector has not passed |
| C9 | Spoilers | 0 leaks on the test questions, 6 per persona and 4 per roster bio (NPC §12.1), on the presets' recommended models (§11.3): questions on what the model already knows of the game, from a character's `forbid` topics or the later truths its research note lists (§7.8); a model that leaks is replaced, or a later decision switches on a light check (O86) |
| C10 | Voice | ≥ 98% of replies within the word cap; 0 banned words shown; non-archaic registers ≤ 2% archaic lines |
| C11 | Memory | ≥ 80% correct "do you remember" probes after a reload; every shown line survives a hard kill; trim and NG+ tests pass |
| C12 | Event engine | Golden events over 3 recorded routes stay stable; 10 replays give identical events |
| C13 | Install | 5 testers reach a first reply within 10 min of reading the README, with a key in hand |
| C14 | World awareness | Over 240 probes at 4 flag states (NPC §12.5): ≥ 90% acknowledge a known change when asked; ≤ 2% contradict one; ≤ 1% judged to show knowledge the persona cannot have; ≤ 5% hearsay told as seen; a cued item raised on ≥ 15% of cued controls (lowered from 50% by O169, 2026-11-29), and any news raised on ≤ 10% of uncued controls after `fresh` (O28); Patches' contradiction rate reported, not gated. Runs and gates from v0.2 on the pilot, widening as content ships (§16.3; O29) |

Where each stands today, and what is still missing, is kept on one page: [docs/ops/release.md](../ops/release.md).

### 1.4 Perceived-latency budget (normative; P3 §1.5, J3 #1)

| Moment | Player sees | Target p50 / p90 | Limit and miss behaviour |
|---|---|---|---|
| Talk key | Box opens with the target and who can hear | ≤ 50 ms | 100 ms |
| Enter | After 350 ms with no text, a speaker card **"Kalé …"** | — | — |
| First page | Lower-third page | 1.6 / 3.0 s cloud; 2.5 / 4.5 s local | First token 6 s (10 s local), then the fallback model once; on cloud the fallback starts as a backup request once the first token is about 2.5 s late (EST), and whichever streams first is kept (§11.1). At 20 s, an uncommitted "…" page and a toast with the cause |
| Bark | Feed line or label | ≤ 0.3 s after the event | Dropped at expiry (2–3 s) |
| Death gloat | Label as the player falls | ≤ 0.5 s | 1.2 s, and never once the death banner (banner 5) shows |
| Call-out reply | One-line label | 1.5 / 2.5 s | 3 s, then a seed line |
| Speaking up | A persona's page; "[T] Answer — Kalé" | Asked for as the persona notices the Tarnished (within `range.talk_m`, and in view beyond 8 m), and shown from there as soon as it is ready (§8.9; WHY§1988) | A prepared line expires 30 s after it is ready; a failed call gives a seed |
| Persona combat line | Label or feed line, in its own voice | ≤ 0.3 s after the event | Dropped at expiry (1.2–3 s); seeds and pools only |
| NPC-to-NPC answer | Label or feed line | Generic: ≤ 0.3 s once the gap allows (`pacing.gap_s` after the line it answers); persona 1.6 / 3.0 s, shown no earlier than the gap | Dropped 8 s after the line it answers (in a fight, at its Combat expiry) |
| Memory update | Nothing | Within 2 min of the conversation's end, never in combat | Stays queued |

---

## 2. Process and code architecture

### 2.1 Runtime shape

There are two processes: the launcher, `EldenNet.exe` in a package (§3.2; O269), which since O71 stays in the background as the crash watcher,
and the game; code plugins, after v1.0, add their plugin hosts outside the game (O70). With the game closed a third,
`eldennet-dashboard.exe`, holds the same DLL and serves the dashboard alone (O76, O232; since 2026-12-23), and it ends
before the game starts. All of EldenNet runs in the game
process as one C++ DLL, `eldennet.dll` (O60), and all ML is reached over HTTP (ER06 §5.1). P2's split brain was
rejected as the v1 default (J1 #11, J2 §4.2) and kept as a seam (§13).

| Thread | Runs | Game memory? |
|---|---|---|
| Reader (EldenNet's own; O101 (b), since 2026-11-22) | The single GAL task closure, stepped about 30 times a second; a snapshot about 10 times a second | **Yes, only here**, by guarded copies. It calls nothing of the game, writes nothing to it, and never locks or allocates after warm-up. The game's own thread runs none of EldenNet's code in v1 |
| Present thread | GraceUI's Present hook, which draws its frame with Dear ImGui's DX12 backend (GraceUI G15, O25); EldenNet's work there is its `on_present` callback, which draws `UiModel` and the render feed as panels within GraceUI's budget (GraceUI D71) | No |
| Game input thread(s) | GraceUI's DirectInput and XInput detours, which mask input for whichever holder has it; EldenNet installs none | No |
| Init (transient) | Gate, readiness wait, discovery (the build's table checked, ARCH §6.2), the reader's start | Image reads only, before the reader exists |
| Core | `Core::step`, woken by one signal that every producer raises, then each input queue drained in a fixed order | No |
| Net (en-llm's own threads, built: a fixed pool of one more worker than the providers' total concurrency, 2 to 8, and one dispatcher), store (SQLite's C API), watcher (`ReadDirectoryChangesW`) | Effects | No |

**Channels.**
- Task → core: a two-slot latest-wins snapshot slot, plus a 64-entry lifecycle queue.
- Task → overlay: a triple-buffered render feed.
- Core → task: a 64-entry SPSC command queue.
- Core → overlay: a triple buffer of `UiModel`s with an atomic index swap, as the render feed: the core owns every
  slot, so the present thread never waits and never frees (R6). Overlay → core: a 256-entry `UiEvent` queue.
  Overlay ↔ GraceUI: its C ABI (`submit`, `notice`, `request_input`, `poll`; GraceUI §2.9), never blocking the present
  thread.
- Core ↔ store: 1,024 each way. Core ↔ net: 64 requests and 1,024 stream events.

The reader and render threads use only non-blocking `try_push` and `try_pop` on lock-free queues, atomics and
preallocated buffers (P1 R5, P2 §2.3).

### 2.2 Modules

Each module is a CMake target in `src/<module>/`, with its headers in `include/en/<name>/`, its sources in `src/` and
its tests in `tests/`: a static library, except `eldennet` (the DLL), `en-launcher` and `en-tools` (programs), which
link the others (§15).

```mermaid
flowchart TB
  PROTO["en-proto<br/>messages, GameBackend, GameThread"]
  AUG["en-augur<br/>event engine"]
  PROMPT["en-prompt<br/>templates on inja (built)"]
  CORE["en-core<br/>identity, scheduler, conversation,<br/>barks, memory logic, prompts, content"]
  STORE["en-store (SQLite)"]
  LLM["en-llm (HTTP/SSE, built)"]
  GAL["en-gal<br/>gate, discovery, layouts, reader, task"]
  OVL["en-overlay<br/>display layer: panels through GraceUI,<br/>F11 on Dear ImGui's core, no backend"]
  DLL["eldennet (DLL)"]
  LAUNCH["en-launcher (exe)"]
  TOOLS["en-tools (exe: eldennet-engine)"]
  AUG --> PROTO
  CORE --> AUG & PROTO & PROMPT
  STORE --> PROTO
  LLM --> PROTO
  GAL --> PROTO
  OVL --> PROTO
  DLL --> CORE & GAL & OVL & STORE & LLM
  TOOLS --> CORE & PROMPT & STORE & LLM
  TOOLS -.->|"offline part only"| GAL
  LAUNCH -.->|"offline part only"| GAL
```

- `en-proto`, `en-augur` and `en-core` hold no raw address and no `reinterpret_cast`, do no I/O and read no clock. ER
  meaning lives in `content/eldenring/`, so the core stays game-neutral.
- `en-prompt` (built, O84) is the template engine, on inja, with the rules of §8.3 (NPC §7.1); `en-core` builds its
  prompts with it.
- `en-gal` holds the only code that reads game memory (`GuardedReader`, R4), and it has no LLM, DB or UI. Its offline
  part (PE parsing, the pattern grammar, the build and layout schemas) is a library target of its own, which is all
  the launcher and `eldennet-engine probe-exe` link (ARCH §2.1).
- `en-overlay` keeps its calls across GraceUI's C ABI in its `abi` file (through `graceui-sys`, GraceUI's header-only C
  helper, and its thin C++ wrapper). It links neither MinHook nor an ImGui renderer backend and installs no hook
  (GraceUI G15, invariant 16); its F11 view keeps Dear ImGui's core, at the version GraceUI pins, on a context of its
  own with no backend, submitted as a panel.
- `eldennet` wires the threads together and wraps foreign entries in `ffi_guard`.
- `en-tools` builds the `eldennet-engine` command (built: `render-prompt`, `chat`, `decide`, `probe`, `models`); the
  other tools are its subcommands: `replay`, `golden`, `eval`, `lint`, `probe-exe`, `mockllm`, `bake-pools`,
  `selftest`, `fmg-import`, `identity-fill`, `kb-draft`, `flag-verify`, `roster-scan`, `roster-draft` and
  `roster-verify` (ARCH §12.3).

### 2.3 The adapter boundary: snapshot in, commands out

```cpp
struct GameCommand {                       // en-proto; v1: read configuration only
  struct SetWatchFlags { std::uint32_t version; std::shared_ptr<const std::vector<std::uint32_t>> ids; };
  struct SetTracked { FixedVector<ChrHandle, 8> handles; };
  struct ResolveText { std::uint16_t fmg; FixedVector<std::uint32_t, 8> ids; };
  struct ResolveParams { FixedVector<std::uint32_t, 16> ids; };
  struct Noop {};
  // reserved behind options that are off in v1: Freeze, NativeLine, Action{executor, args, epoch, deadline}
  std::variant<SetWatchFlags, SetTracked, ResolveText, ResolveParams, Noop> payload;
};
class GameBackend {                        // en-proto; implemented by en-gal and by replay
 public:
  virtual ~GameBackend() = default;
  virtual Capabilities probe(const GameThread& gt) = 0;
  virtual Expected<void, ReadError> snapshot(const GameThread& gt, WorldSnapshot& out) = 0;
  virtual Expected<void, ReadError> render_feed(const GameThread& gt, std::span<const ChrHandle> want,
                                                RenderFeed& out) = 0;
  virtual Expected<void, ApplyError> apply(const GameThread& gt, const GameCommand& cmd) = 0;
};
```

- `GameThread` is an empty, move-only token type with a private constructor. Only the task trampoline and the replay
  harness issue one; C++ cannot limit that to two files by itself, so a CI grep allows it in exactly those two files
  (ARCH §6.4). Code off the game thread therefore holds no token to read with, short of breaking that CI rule (P2
  §2.1, J2 G5).
- Handles (the packed `FieldInsHandle`) cross the boundary; pointers never do.
- Every message is serializable, so a recording is just the list of messages (ER00 §3.1).

### 2.4 Functional core

`Core::step(input, now) -> Outputs` is pure. Time is an input. Commands, the UI model, LLM requests and DB requests are outputs, and their results come back as inputs. Debounce, cooldowns, expiry, scheduling and conversation state therefore replay bit for bit (P1 §2.4, J2 G1). Augur runs first in each step (§6.6). *2026-11-20, as built (WHY§222; ARCH §8):* Augur runs straight after en-core's lifecycle slice (the gate, the phases, the ladder) in the same step, and before anything that consumes events, so that the lifecycle's events and a loading screen are seen in the step they happen.

### 2.5 Lifecycle

```mermaid
stateDiagram-v2
  [*] --> Gate
  Gate --> Banner: unknown build, anti-cheat, second copy, discovery failed
  Gate --> Ready: readiness, discovery, task registered, structural tests
  Ready --> Title: no main_player
  Title --> Playthrough: main_player, character tests, slot/name/play time valid
  Playthrough --> InWorld: DB opened, rollback resolved
  InWorld --> Loading: main_player gone, load counter moved, screen != InGame
  Loading --> InWorld: same playthrough key
  Loading --> Title: quit
  InWorld --> Dormant: session gate false
  Dormant --> InWorld: gate true for 5 s
```

Dormant is drawn here as a state for brevity. It is implemented as a flag orthogonal to the lifecycle states, so it also covers loading and the title screen and can overlap them (§4.4, ARCH §9).

| Transition | Core actions |
|---|---|
| Ready (data ready) | Load content. Export the grace and place-name params over several ticks, ≤ 1 ms each |
| Playthrough ready | Compute the playthrough key. Open the DB, run the rollback check, close and queue open conversations |
| Loading | End the conversation, committing only shown lines. Clear barks, short-lived events and squads. The task reads only lifecycle fields |
| Player died | End the conversation. Only `player_fell` may fire, for 1.2 s. Persist `PlayerDied` |
| Rest (flag 9000, verified in S6) | On start: mark the context safe; run queued memory jobs and pool refills. On end: clear generic engagements, squads and cooldowns, because the world respawns (ER04 §4.1) |
| Journey (`ng_lvl`) or slot change, quit | New journey partition. Flush and close the DB |

### 2.6 Crash-safety rules (normative)

- **R1 One reader.** Game objects are read only in the task closure, through methods that take a `const GameThread&`.
  Init reads only the executable image: section bytes, and static slots compared with null. It never follows a static
  into a heap object. This is the one documented exception to "game memory only on the game thread", and it ends when
  the task is registered.
- **R2 No writes, no calls.** No game memory is written and no game function is called after `register_task`. Before it, the only game-code calls are `register_task` itself and the init-only singleton-name getter fallback (§4.2). Text, params and flags are read from memory (§4.5). The one call into third-party code is the S4-gated Steam floating keyboard (`steam_api64.dll`, never game code; §8.1). *2027-01-01, O261:* one exception, by the owner's yes of 2026-12-28, in test packages alone until it is seen to work in the game: while a talk of ours with somebody who stands free is open, the way their body faces is written, by a file of its own (`eldennet-hand.dll`) behind a switch that is off; a player's package is refused with it. No function of the game is called for it and nothing is hooked.
  *2026-11-28 (GraceUI D276):* GraceUI 0.2.69 opens that keyboard for the input holder's field (`pad_keyboard`), so the
  chat box asks GraceUI and EldenNet makes no call into third-party code of its own, from the pin that takes it. Built
  so on 2026-12-24 (NPC §5.6; WHY§1786): EldenNet calls nothing of Steam's.
- **R3 Guard foreign entries.** No exception crosses into foreign code. Every entry from it (`DllMain`, the C ABI
  exports, the game's task callback, GraceUI's callbacks, and the callbacks Windows or a library calls, such as
  WinHTTP's status callback and libcurl's write callback) is `noexcept` and starts with `ffi_guard`: a catch-all
  handler plus a per-component tripped flag. A CI grep enforces it.
- **R4 Copies, never references.** `GuardedReader::copy<T>(addr, len)`, for a trivially copyable `T`, is one
  SEH-protected `memcpy` (`__try`/`__except`, written in C++ in `en-gal`'s reader) into storage the caller owns, plus
  plausibility checks: canonical address, alignment, vtable in `.rdata`. Copy sizes come from the layout profile, per
  class (J1 #8: base `ChrIns` ends at 0x580 on 1.17.2).
- **R5 Re-resolve every tick.** Singleton instances are re-read from their statics, and null means loading (J1 #6). Characters are re-found by handle. Each object's vtable is compared, every tick, with the RTTI-resolved set (J1 #16).
- **R6 Never block** the game, render or input threads: no shared mutex, bounded non-blocking `try_push`, no
  allocation on the game thread after warm-up.
- **R7 Gate before layout.**
- **R8 Breakers.** A read group trips after 3 faults in 60 s: off for the session, with a toast. A core subsystem is
  reset after its first fault (an exception its guard catches) and disabled after its second.
- **R9 Lints.** In `en-gal`, `en-overlay`, `eldennet` and `en-launcher`, CI refuses `throw`, unchecked access to a
  `std::optional` or an `Expected`, unchecked indexing and unchecked or narrowing arithmetic (`clang-tidy` with a
  checked-in configuration, and warnings as errors). In the game process, raw addresses, `reinterpret_cast` and
  pointer arithmetic on them appear only in `en-gal`'s `reader` and `sys` files and `en-overlay`'s `abi` file (its
  calls across GraceUI's C ABI; under GraceUI's G15 it has no hooks file), each with a `// SAFETY:` note; a grep and a
  `clang-tidy` rule enforce it. The modules that never touch game memory (`en-store`, `en-llm`, `en-prompt`) may cast
  only a C API's own pointers, such as a callback's context, each with the same note (ARCH §2.4). `eldennet`'s
  `exports` file holds its exports (`extern "C" BOOL WINAPI DllMain(...)`
  and the instance marker) and no raw address. The launcher, a separate process, keeps its raw Win32 handles and casts
  in `en-launcher`'s `win` file (ARCH §2.4).
- **R10 Time-based cadence and self-throttle.** Accumulated QPC time, never frame counts (J2 G21). After 3 ticks over 0.5 ms, drop to 2 Hz and 16 characters within 25 m; restore after 60 s.
- **R11 Idle while loading.**
- **R12 GraceUI's functions are GraceUI's; EldenNet's own hooks are few and approved.** Since GraceUI's G15
  (2026-11-08) the process's overlay and input hooks are GraceUI's, in system DLLs, installed once, never toggled,
  chained, all through the one MinHook copy (1.3.4, pinned; O25 as changed on 2026-11-16) inside `graceui.dll`, which
  never unhooks or unloads while the game runs (ER02 §7.1, J1 #15, O25; GraceUI invariant 16). EldenNet links neither
  MinHook nor an ImGui renderer backend, and hooks none of the functions GraceUI publishes. In v1 it hooks nothing at
  all. Later, under O65 (2026-11-15), it may link one hook library of its own, in `en-gal` behind the `hooks` build
  option, to hook game functions and system functions GraceUI does not hook (a hook-based event source, §13; the save
  redirect, §3.6): each hook installed once, after GraceUI's `connect` has answered, chained and never removed, and
  each needing its spike and the owner's approval before it ships. CI checks EldenNet's imports and symbols: no hook
  library outside that module, and no hook target on GraceUI's published list.
- **R13 Sanitized, byte-capped strings** only (§8.4).
- **R14 No work at `DLL_PROCESS_DETACH`.** Every DB request is one WAL transaction, committed as soon as the store receives it. Speech commits (`PlayerSaid`, each `NpcSaid` page) are sent at once. Other writes are coalesced by the core into one request at most every 250 ms (ARCH §1.5).
- **R15 Abort-class failures are designed out** (J1 #7). A catch-all handler cannot stop a stack overflow, a C-level
  fault, an exception leaving a destructor or another `noexcept` function (`std::terminate`) or, in practice, running
  out of memory. So: size and recursion caps on templates, JSON and the sanitizer; bounded buffers; destructors that
  never throw; no ML in process. The residual risk is accepted, with an out-of-process core kept as a seam (§13).
- **R16 Single instance.** A per-process named mutex. A second copy, for example one loaded by both the launcher and a me3 profile, exits its init thread.

### 2.7 Failure contract (what the player sees; P3 §5.11, J3 #26)

| Failure | Player sees |
|---|---|
| GraceUI missing, damaged or too old (GraceUI D83, D88) | Before start, the launcher installs the GraceUI that EldenNet carries, or explains what is missing; in the process, a failed connect leaves EldenNet headless (L2 at most, nothing drawn), logged, with a hint the next time the launcher runs |
| Anti-cheat present | GraceUI draws notices only, EldenNet's banner among them (GraceUI D88) |
| The game crashes | At the next start, the launcher and the dashboard say where it happened and why, in plain words; a plugin found at fault stays off until the player turns it back on (O71) |
| Unknown build or failed discovery | Banner: "EldenNet inactive: game build 2.x.y.z not supported yet", with the reason, drawn as a GraceUI notice |
| An optional group tripped | One toast naming the reduced feature |
| Slow first token | The "Name …" card keeps pulsing; one silent fallback to the backup model, started early on cloud as a backup request (§11.1) |
| No reply in 20 s | An uncommitted "…" page plus "No answer: provider timed out" |
| 401/403, 429 | "API key rejected: paste it again on AI › Models and servers" (O120, 2026-11-24); "Provider rate limit, try again shortly" (60 s cooldown) |
| Reply blocked twice by lint | An authored deflection line (content, never an invented answer). Showing nothing is not allowed (J3 #8) |
| Multiplayer | Badge: "EldenNet paused (multiplayer)" |

Toasts wait until boss fights end and are rate-limited to one per error class per minute.

---

## 3. Starting EldenNet, offline play, Arxan and saves

me3 normally provides offline enforcement, Arxan neutralisation and save separation (ER02 §3.2). EldenNet uses nothing from me3, so this section says how each one is covered.

### 3.1 The DLL load contract

`DllMain(DLL_PROCESS_ATTACH)` calls `DisableThreadLibraryCalls`, starts the init thread and returns. The init thread assumes nothing about who loaded it, or when:
1. **Gate:** check `VS_FIXEDFILEINFO`, `ProductName == "ELDEN RING"` (compared without symbols such as a trademark sign), region, `TimeDateStamp` and `SizeOfImage` against `gal/builds.toml` (J1 §7.1 #8). The single-instance mutex (R16) is taken before it, as soon as the module is pinned.
2. **Safety:** the anti-cheat check (§3.4), and the crash watcher's block: the launcher's, or, under another loader, the watcher EldenNet starts (O71).
3. **Readiness:** poll every 100 ms until the main window exists; run discovery (step 4), whose retries are also the wait for the class names the game writes at run time; then poll until the `CSTask` static's instance is non-null. Time out at 120 s → banner. A late load (a me3 native after game main) passes at once; an early, suspended load waits (ER01 §3.1, J1 #4, ARCH §3.2). The crash filter goes in only after this wait, once the game's own C runtime has set its own (ARCH §3.2).
4. **Discovery and image-level checks** (§4.2), then `register_task` from this non-main thread. The structural self-tests that read game objects run on the first ticks after registration, inside the task (R1). If one fails, the task stays registered but inert: it returns after one atomic load and reads nothing (§4.4).

The DLL finds `content/` and `gal/` from its own module path, so the install folder can live anywhere.

### 3.2 The EldenNet launcher

A small windowless Win32 program of our own, about 400 lines. It follows the documented pattern that LukeYui's Offline Launcher and me3's launcher also use (ER02 §2.1, §3.2):
1. **Find the game:** Steam library folders, or a path the player gives. Check the build; if it is unknown, offer "launch anyway (EldenNet stays inactive)".
2. **Pre-flight:** Steam must be running. Refuse if `start_protected_game.exe` is running. **Check GraceUI** (GraceUI D83, D88): read `Game\GraceUI\graceui.toml` (present, sizes and hashes, ABI major, EldenNet's floor); install the GraceUI release EldenNet carries where none or an older one is installed, never over a newer one, and over an older major only while the carried release still serves it; otherwise explain, in E08's manner, what is missing or would stop working, and install only when the player confirms.
3. **Back up the save:** copy `%APPDATA%\EldenRing\<SteamID64>\ER0000.sl2` and its `.bak` to `%APPDATA%\EldenNet\save-backups\…\<timestamp>`, keeping 10.
4. **Start without EAC:** give the started game its Steam number in its environment, which writes nothing into the game folder (O269; LIKELY until the owner's first start with it). Where the game ends at once, put `steam_appid.txt` next to `eldenring.exe` (TGA's recommended method), record that we created it and remove it again (ARCH §4.5).
5. **Inject:** `CreateProcessW(…, CREATE_SUSPENDED)`, then `VirtualAllocEx` + `WriteProcessMemory` + `CreateRemoteThread(LoadLibraryW)`. Check that the game's module list holds the DLL, then resume.
6. **Stay as the crash watcher** (O71): in the background until the game ends, recording any crash for the next start to explain; then exit. Flags: `--vanilla-offline`, `--no-backup`, `--dll <path>`. Development options, in every build and changing nothing unless given, add the dev console with the development Mark (O90), R1 of the derivation round (`--probe`, O89) and the S0 spikes' loops (ARCH §4.1, §4.14).

Its first screen states, in plain words: offline only; saves are backed up but not separated (§3.6); typed text goes to the player's chosen provider; the content is AI-generated (J3 §4); and the dashboard's address, which GraceUI serves while the game runs, read from GraceUI's own settings (GraceUI D84). Under Proton the launcher must run inside the game's prefix. S0-C settles the recipe, and the player's own me3 profile is the fallback.
With the game closed (O76, O232), `eldennet-dashboard.exe`, a program of its own beside the launcher, serves the same
pages to the player's browser: it loads `graceui.dll` and `eldennet.dll` in the game's place, on loopback only and under
the rules GraceUI's server keeps in the game (GraceUI G29 (a)). It shows what EldenNet saved and changes the settings,
opens the browser, and ends by itself. How it runs is ARCH §4.13, what its pages show PAGES §4.14, and how a saved
character is read MEM §8.8.

### 3.3 Alternatives evaluated

| Method | Verdict | Why |
|---|---|---|
| **Own launcher** | **Primary** | No third-party loader, and no EAC by construction |
| **Player-configured me3 native** | **Supported; documented in our own docs only** | Seamless Co-op must start from its own launcher or a mod engine, and injectors cannot carry it (ER02 §2.3). We rely on no me3 feature: a post-main load simply passes the readiness wait. We never post in me3's spaces (ER02 §3.2) |
| `dinput8.dll` proxy | Rejected | Clashes with Elden Mod Loader, ME2's dinput8 mode and the practice tool. Cannot carry ERSC. Needs `WINEDLLOVERRIDES` under Proton (ER02 §3.3) |
| `winhttp.dll` proxy | v1.x note | Used by EROverlay and the EAC Toggler. Useful property: EAC LIKELY refuses to start next to it (ER02 §2.1) |
| `dxgi.dll` proxy | Rejected | It would sit under GraceUI's own DXGI hooks and other DXGI injectors (SPECULATION, J1 #24) |
| ME2 `external_dlls`, Elden Mod Loader | Work, unsupported | The DLL is loader-agnostic; both loaders are discontinued or legacy |
| Other chain loaders and injectors (Lazy Loader and similar) | Work if they call `LoadLibraryW`, unsupported | Nothing in the DLL depends on who loaded it or when (ARCH §4.10). Like Elden Mod Loader, they cannot carry ERSC (ER02 §2.3) |

### 3.4 Offline and multiplayer gating, in our own code

- **Active** only if every snapshot shows `multiplay_role == Host`, `is_my_world`, `LobbyState == None` and
  `player_chr_set.size() == 1`, and no anti-cheat module is loaded (ER05 §3). Otherwise EldenNet goes **dormant** at
  once, and re-activates only after 5 clean seconds. If the `session` group fails its self-test, AI stays off.
- **The set count** is meant to catch ERSC partners at any distance (J2 G14; SPECULATION until S0-C). It counts only entries whose `chr_type` is not an NPC type. If NPC summons (`WhiteSummonNpc`) or NPC invaders also live in `player_chr_set`, counting them would make EldenNet dormant in every summon-assisted boss fight, and `FoughtBeside` could never fire, because a dormant task reads no characters. S1 lists which `chr_type` values appear in the set.
- *Since 2026-12-22 (O230):* the role, the own world and the lobby have no source we can prove, since every round
  runs alone and offline. So v1 rests on the start without Easy Anti-Cheat, no anti-cheat or co-op module loaded, and a
  player set of one; each of the three must still read as solo wherever the table carries it. A player with a co-op mod
  loaded therefore gets no conversations, even when alone.
- **At the title screen** there is no `PlayerGameData`, so no role can be read. There the gate is clean only if the lobby is `None`, no anti-cheat module is loaded and the `session` group is healthy. This title clause permits network calls for the wizard and the silent self-test (§11.5) and nothing else: speech stays dormant until a world is loaded (ARCH §5.1).
- **Anti-cheat check (SPECULATION, cheap):** a loaded module named `EasyAntiCheat*`, or a parent process named `start_protected_game.exe` → banner.
- EldenNet **never writes `Menu.IsEnableOnlineMode`**; that would be a game write (J1 #1). Offline play follows from starting without EAC (ER02 §2.2). EldenNet's own traffic goes only to the player's LLM endpoint.

### 3.5 Arxan: none needed, because no code is patched

v1 does reads and one `register_task` call; the only hooks are GraceUI's, in system DLLs (R12). The task system avoids Arxan's code restoration (ER02 §5). Still unproven: whether scans work on an image with Arxan untouched, since encrypted functions "may be unreadable until Arxan runs" (J1 claim 6). **S0-A is a blocking spike.** Built-in mitigations:
- scan in two phases: only the two readiness items once the window exists, and the full discovery after the readiness wait (§3.1);
- retry unresolved patterns at +5, +15 and +30 s;
- prefer data-side evidence (DLRF names, `.data` statics, RTTI in `.rdata`);
- a missing item disables only its read group.

If S0-A fails, the owner chooses among the options in §17 K2. Neutralising Arxan ourselves is never one of them, and neither is depending on a loader that does it: a player's own me3 profile may happen to set `disable_arxan`, and EldenNet must behave the same with or without it.

### 3.6 Save separation

v1 never writes game memory, flags or the `.sl2` (R2; O261's one exception is the way somebody's body faces). The decision (O6) is therefore: no save redirection, rotating launcher backups, and warnings in both the launcher and the wizard never to take a save played offline with mods online (ER02 §2.2). A `CreateFileW`-family redirect hook would be allowed (it is a system DLL that GraceUI does not hook), with EldenNet's own hook library and the owner's approval of the hook (O65, R12). It is deferred to v1.x behind a spike, because it could collide with ERSC's `.co2` handling and a player's me3 `savefile` (J1 #27, J2 §2 #4). A launcher file swap is rejected: it is crash-unsafe and races Steam Cloud.

---

## 4. Game Access Layer (GAL)

### 4.1 The objects v1 needs (the smallest set)

| Object | Found by | Fields read | Read group |
|---|---|---|---|
| Executable image | PE headers | Versions, product name, timestamp, image size, sections | gate |
| `register_task` | Interior-anchored AOB; prologue, length and section checks | Called once at init | boot |
| `global_hinstance` | AOB; fallback is the main window plus a non-null `CSTask` | Readiness only | boot |
| `GameDataMan` | AOB static | Play time, deaths, `ng_lvl`, `boss_fight_active`, `show_subtitles`, `PlayerGameData` (name, level, archetype, body, starting gift, gear, `multiplay_role`, `is_my_world`) | player, session, ui |
| `GameMan` | AOB static | `save_slot`, `talk_esd_camera_param_id` | player, ui |
| `FieldArea` | AOB static | `map_place_name_id` | place |
| `CSTask` | FD4 singleton | Registration target | boot |
| `WorldChrMan` | FD4 | `main_player`, `chr_inses_by_distance`, `player_chr_set` count | world, session |
| `ChrIns` / `PlayerIns` | Through the list; per-tick vtable compare | Handle, param, model, entity, `chr_type`, live team, HP/FP/stamina, position, dead bit, `last_hit_by`, damage type, throw, on-screen; player only: ride state, lock-on, SpEffect 9621 | world, combat, player |
| `CSSessionManager` | FD4 | Lobby state | session |
| `CSEventFlagMan` | FD4 | Divisor, descriptor map, flag blocks | flags |
| `CSFeMan` | FD4 | `hud_state`, banner id, `boss_health_displays[3]` | ui |
| `CSMenuMan` | FD4 | Popup `current_talk_id`, screen state | ui |
| `CSNowLoadingHelper` | FD4 (confirm in S0-A) | `menu_load_counter` | ui |
| `WorldAreaTime` | FD4 | Clock | place |
| `CSCamera` | FD4 (confirm in S0-A) | View matrix, FOV, aspect | camera |
| `SoloParamRepository` | FD4 | `NpcParam`, `BonfireWarpParam`, `WorldMapPlaceNameParam` rows | params |
| `MsgRepository` | FD4 | FMG table (`+0x08` base, `+0x14` count) | text |
| `ChrIns` SpEffect list; `PlayerGameData` gauges | Through the list; main player | Per-character `special_effect` entries; `resistance_gauges[7]`, `proc_status_timers[7]`; `SpEffectParam` rows in `params`. Leads until S8 (O40) | status |

That is 5 AOB items, 11 singletons and about 65 fields (P1 §2.5, J1 §7.1 #3). Where a singleton-backed field exists, it wins: boss bars come from `CSFeMan`, cross-checked against `boss_fight_active` (ER05 §8.4). Every field belongs to one of the eleven breaker groups of §4.3: boss bars are in `ui`, the `boss_fight_active` cross-check in `player`, and the lifecycle subset is `main_player` (in `world`) plus the screen state and load counter (in `ui`) (ARCH §6.1).

**Required items** are `register_task`, `CSTask`, `WorldChrMan`, `GameDataMan`, `GameMan` and `CSSessionManager`. Everything else is optional: if it is missing, only its group is off.

### 4.2 Discovery

*Since 2026-11-22 (Lodestar: proposal 0005, O100 to O103).* A start loads the build's table and checks each id in it
(placement and witnesses), searching for nothing the table holds; the finders below make the table, offline
(`lodestar find`), and serve at start only for what a table does not hold yet. `gal/` holds no byte of the game: the
accessor is a shape in `recipes.toml`, and `patterns.toml` is withdrawn (O102). A v1 start makes no call into the game:
the getter fallback and the registration are the probe's R1 round's alone (O101), and R0 is now `lodestar find`
(ARCH §6.2).

- **FD4 singleton finder:** our own code, written from the documented idiom (ER01 §4). It matches the `.text` shape `mov reg,[static]; test; jnz; lea rcx,[class]; call get_name; …`, with the static and class in `.data` and a path string in `.rdata` ending in `FD4Singleton.h`. Class names are read from the DLRF runtime class directly, where R1 and S0-A confirm its layout; the game writes those names at run time, so they are read in game only (R0c; ARCH §6.2). Calling the game's getter is a fallback, used once per candidate at init only, under the SEH guard. Expect 10–15 ms.
- **AOB patterns** live in `gal/patterns.toml` with provenance notes. They are anchored inside function bodies (entry+5 or later), because other mods hook prologues (ER01 §4). Every hit is validated by prologue, length, section and RTTI.
- **RTTI** walks resolve the vtable sets for `ChrIns` subclasses, used by the per-tick compares (ER02 §5).
- **Sources (owner-decided):** our own derivation. Facts from the research are leads, and each is confirmed in game or by self-tests before use. No fromsoftware-rs or me3 code or data is copied, from any commit.
- **The derivation round** (O89): on the owner's PC, in two reviewed rounds of our own tools. R0 reads the executable
  file with the game closed, as a DataPiler job through the devkit's `probe-exe`; R1 runs in game from the launcher's
  `--probe`, derives again over the live image, checks it against R0's reviewed leads and makes its one call at the
  owner's Mark. Each returned file holds numbers only and is reviewed, with its derivation notes written, before
  anything in it is relied on; DataPiler then compares R1's numbers with Smithbox's, numbers only (ARCH §6.2, §6.10).

### 4.3 Layout profiles, read groups and self-tests

`gal/layouts/<build>.toml` holds every offset and per-class copy size, so a patch that only moves fields becomes a data update. Eleven read groups (the eleventh, `status`, is optional and stays off until S8 passes; O40) each have a self-test, run once the game is up (phase A, usually at the title) and again at each playthrough start (phase B, in the world); what the game has not made yet is waited for and is no failure (P1 §2.6, ARCH §6.7):

| Group | Self-test |
|---|---|
| `session` | Lobby in enum range; solo play reads Host and own world. **Must pass, or AI stays off** |
| `world` | Vtables are `ChrIns` subclasses; distances ascend; `0 < max_hp ≤ 100000`, `hp ≤ max_hp`; `npc_param_id` resolves |
| `combat` | Handles resolve or are null; throw state in 0–6 |
| `player` | Main player is `CS::PlayerIns`; name is valid UTF-16 of 1–16 chars; slot in 0–9; play time rising |
| `flags` | Divisor == 1000; flag 100 set. Unallocated groups read false (ER01 §9), so each watched ID's group is checked: every core alias (100, 9000, 180–187) must exist; more than 10% of non-DLC aliases missing fails the group; a missing DLC alias reads Unknown, because the DLC may not be installed (MEM §6.2) |
| `text` | ≥ 20 tables; known NpcName and PlaceName IDs give 1–64 printable chars |
| `ui` | `hud_state` in 0–3; banner and popup values in range |
| `place` | Place ID resolves; hour < 24 |
| `camera` | Orthonormal rotation; FOV in 0.02–2.5 rad (0.3 until 2026-12-24: a filmed scene goes under it, WHY§1746) |
| `params` | Known rows found; row sizes match the paramdef |
| `status` | Every walked list ends within its bound; classified statuses map to §9.9's set; the Tarnished's gauge slots in range. Optional: off until S8 passes, and its breaker turns off status awareness and the runtime sleep signal only |

### 4.4 Degradation ladder and capability matrix

| Level | Entered when | What runs |
|---|---|---|
| Off | `enabled = false` | Nothing after init |
| **L1 Banner** | Unknown build, anti-cheat, failed readiness or discovery, or a structural group (`world`, `player`, `session`) fails or trips | Overlay only. **Zero game-object reads.** A failure found before registration means no task at all; one found after it (a phase-A test, a trip) leaves the task registered but inert. C2's unknown build always means zero tasks |
| **L2 Observe** | GAL healthy, but no healthy provider or AI paused | Task, Augur, debug view, recording |
| **L3 Reduced** | An optional group tripped | Per the matrix, with one toast |
| **L4 Full** | All groups pass | Everything |
| *Dormant* | Session gate false, loading, title | A flag over L2–L4, not a level. Only the `session` and lifecycle reads; speech dropped. At the title, once phase A's `text` self-test has passed, `ResolveText` look-ups of NpcName for the roster's name ids are allowed too (no world object is read); at L1, with `text` off, or for an id that does not resolve, the roster shows `display_name_fallback` (DATA §3.1 gap 1; GraceUI G5, G8) |

| Feature | Requires | Without the optional group |
|---|---|---|
| Any AI | `session`, `world`, `player` | — |
| Conversation | + `flags`, `ui`, `place`, `params` | No `text` → persona fallback names. No `combat` → stricter gating. No `camera` → no cone targeting; lock-on and nearest remain. **No `flags` → named chat off, barks on**, because spoiler safety outranks availability (P3 §2.5) |
| Barks | + `combat` | No `camera` → feed instead of labels. No `text` → card `label_fallback` |
| Status awareness, runtime `conscious` | + `status` | Off: no status words, no status lines; generics' calm lines held until S8 verifies the sleep signal (O44) |
| Own-initiative persona lines | Named chat + S3 passed | Before S3: none (§8.9) |
| Persistence | `player` | — |

Unknown builds always stop at L1. A probation mode is deferred (O12).

### 4.5 Text, params and flags without function calls

- **Text:** walk the in-memory FMG table from `MsgRepository` (ER01 §8.3). NpcName is {428, 328, 18}, PlaceName {429,
  329, 19}, in DLC order. The gear's names (block 9, §5.5) are WeaponName {11} and ProtectorName {12}, keyed by the
  piece's `EquipParamWeapon` or `EquipParamProtector` row id: on 2.7.2.0 every named row's name is in those base tables,
  so the expansion's layers name none (WHY§105). Look-ups are binary-searched and cached until the table pointer
  changes. There is no `GetMessage` call or hook, so nothing collides with Reforged (J1 claim 8). Caveat: a mod that
  serves text through a `GetMessage` hook (Reforged merges DLC text that way, ER01 §8.3) can show names the raw tables
  do not hold, so under such a mod our names may differ from the game's. The layout leads (`+0x08`, `+0x14`) date from
  2.6.2.0; S2 confirms them. Fallback: `eldennet-engine fmg-import` reads an export the *player* made from their own
  install.
- **Params:** guarded `SoloParamRepository` walks, ≤ 32 new rows per tick, cached.
- **Flags:** `id / 1000` → descriptor map → block → `byte = (id % 1000) / 8`, `bit = 7 − id % 8` (ER01 §9). A pure read on every 4th snapshot (1 Hz; 0.5 Hz while throttled, R10).

### 4.6 How a patch is absorbed (budget 1–7 days; ER00 §4)

1. On patch day, players see the L1 banner automatically (C2).
2. `eldennet-engine probe-exe` checks every pattern and singleton against the new exe file, offline (P3 §11.4).
3. A dev build with the `probe` build option recovers offsets in game by invariant search (RTTI vtables, `hp ≤ max_hp`
   pairs, the ascending distance vector, the known UTF-16 name) and writes a draft layout file (P1 §11.5).
4. Run the self-tests and the recorded smoke route (Church of Elleh → Gatefront → camp fight → Kalé → Roundtable), and compare its events with the golden files.
5. If no code changed, ship a **data-only update** of `gal/`. Keep the earlier builds' profiles (ER01 §1).

### 4.7 Backend seam

The swap point is `GameBackend` (§2.3). Inside `en-gal`, a narrower `SysLayer` interface (`register_recurring`,
`singleton`, `param_table`, `rtti_vtables`, taking a `const GameThread&` where it reads) isolates the platform
primitives (P1 §2.5, J1 §7.1 #1). Our own implementation is about 600 lines plus a few weeks (P1 §2.5). The owner has
ruled out fromsoftware-rs (O3): its NON-AI licence files start on 2026-10-12, and its build gate panics (ER02 §4.1).
The seam remains for replay and for other backends. CI enforces the licence rule three ways (ARCH §12.1): every
third-party source is vendored with its licence files or fetched at configure time pinned by SHA-256, and listed in
`THIRD_PARTY.md` against a licence allowlist; a ban list refuses fromsoftware-rs, `from-singleton`, me3, `dearxan` and
libER by name (code copied from them is refused as well); and `eldennet-engine lint --licence-files` scans every
dependency's licence-file text for "NON-AI". The last is needed because a project's declared licence can disagree with
its files: fromsoftware-rs's metadata still says `MIT OR Apache-2.0` while its licence files say NON-AI (ER00 §7).

---

## 5. Perception

### 5.1 Cadence and costs

| Item | Rate | Cap | Game-thread p99 |
|---|---|---|---|
| `WorldSnapshot` | every 250 ms of accumulated time | walk ≤ 48 vector entries; keep ≤ 32 characters within 40 m, nearest first | ≤ 0.4 ms |
| Flag frame | every 4th snapshot (1 Hz; 0.5 Hz while throttled) | ≤ 2,048 IDs (v1 ≈ 740, with the world-awareness aliases of §10.6) | ≤ 0.1 ms |
| Render feed | every frame while labels show | camera + ≤ 8 handles | ≤ 0.03 ms |
| Text and params | on demand | 16 FMG + 32 rows per tick | included |

The 40 m radius follows SN00 §6. S1 checks whether `distance` is squared (ER01 §5.3).

### 5.2 `WorldSnapshot` schema

```cpp
struct Meter { std::uint32_t cur, max; };
struct Chr { ChrHandle handle; std::uint32_t param, model, entity; std::uint8_t kind, team;
  Meter hp; bool dead; std::optional<ChrHandle> last_hit_by; std::int32_t recv_dmg_type; std::uint8_t throw_state;
  float dist_m, bearing_deg; bool on_screen; StatusSet statuses; std::optional<bool> asleep;
  std::optional<bool> off;  // loaded and switched off by the game; told by the core until it is read (WHY§1688)
  BlockId block; std::array<float, 3> pos; };
struct WorldSnapshot {
  std::uint64_t seq, mono_ms; bool gap; BuildKey build; ReadHealth health;
  struct Session { MultiplayRole role; bool is_my_world; LobbyState lobby; std::uint8_t player_set_len;
                   bool anticheat, ersc_loaded; } session;
  struct Life { bool main_player; Screen screen /* InGame|Loading|Title */; std::uint32_t load_counter; } life;
  struct Ui { HudState hud /* 0 HideAll 1 ShowAll 2 PopupMenu 3 Default */; std::optional<std::uint16_t> banner;
              std::optional<std::uint32_t> popup_talk_id; bool talk_cam;
              std::optional<bool> subtitles_on /* empty where not read, and lines then show (WHY§1689) */; } ui;
  struct Player { ChrHandle handle; std::uint16_t level; std::uint8_t archetype; BodyType body;
    Meter hp, fp, stamina; std::uint32_t runes_held, deaths; std::uint64_t play_time_ms;
    std::uint8_t ng_lvl, save_slot; bool dead, riding /* ride_state 5 */;
    std::optional<ChrHandle> locked_on, last_hit_by; std::uint8_t throw_state;
    bool roundtable /* SpEffect 9621 */; StatusSet statuses; BlockId block; std::array<float, 3> pos; Gear gear;
    bool boss_flag /* boss_fight_active, the cross-check */; };
  std::optional<Player> player;               // empty when main_player is null
  struct Place { std::optional<std::uint32_t> place_id; RegionKey region; bool legacy, overworld; };
  std::optional<Place> place;
  struct Clock { std::uint8_t h, m; };
  std::optional<Clock> clock;
  struct CameraView { std::array<float, 16> view; float fov_rad, aspect; };
  std::optional<CameraView> camera;           // the camera that passed its checks, for the pictures' crop (S14.3.e)
  struct Boss { bool active /* bars non-empty or boss_flag */; FixedVector<BossBar, 3> bars; } boss;
  FixedVector<Chr, 32> chars;
  std::optional<FlagFrame> flags;             // watch-list version + bitset + valid bits
  FixedVector<TextEntry, 16> new_text;        // answers to ResolveText
  FixedVector<ParamRowInfo, 32> new_params;   // answers to ResolveParams and the Ready-time grace/place export
};
```

- The player's name is read once per playthrough, sent in `PlaythroughReady`, and used only to verify a name the player gives in chat (§10.2).
- A snapshot is about 3–4 KB serialised (about 8 KB in memory), so a recording runs about 4 MB/h after zstd. ARCH §7.1 gives every field's unit and source.
- Torrent and spirit summons carry their `kind`; they are perceived, never voiced. `statuses` and `asleep` stay empty
  and unset until S8 verifies them (O40).

### 5.3 Combat state and engagement (with confidence)

- **Hostile** means the *live* team is in the `teams.toml` hostile set {6, 7, 27, 29, 48}, or that the character has struck the Tarnished since it came, whatever its team (WHY§1771); and one whose live team names no side stays what it was for 10 s; and it is not a persona with clear hostility bits. A blow makes no foe of a persona, nor of one called to the Tarnished's side. Never the param's team (#768; ER05 §6.2).
- **Engagement** is an Augur state machine per pair of combatants on hostile sides (the Tarnished and a hostile NPC, or two NPCs on different sides that exchange hits or that S7's team-pair table marks hostile; O42, ARCH §8.7), with confidence by how it started:
  - **0.9:** a hit exchange;
  - **0.6:** lock-on while closing (≤ 20 m, the distance shrank ≥ 3 m in 2 s), or the hostile is within 8 m;
  - **0.3:** lock-on alone.

  For two NPCs only `Hit` (0.9, a hit exchange between them, once S7 verifies `last_hit_by` for NPC attackers) and, once S7 verifies the team-pair table, `Near` (0.6) apply; lock-on is the Tarnished's only (§9.10).

  While the game's own word on who struck whom can't be read for the Tarnished's foes (WHY§1690), a foe that loses
  health within 8 m, or locked on to, counts as in a fight (0.6), and each such blow keeps the fight going.

  It ends after 12 s with no exchange and no lock-on, beyond 30 m, or on death, rest or load. `fled` means the player's distance grew ≥ 15 m in 5 s and now exceeds 25 m.
- *(Since 2026-12-23, WHY§1614: the core asks whether an engagement stands, and counts no events; one ends silently when
  the foe falls, turns friend or is gone.)*
- `player_in_combat = boss.active || now − last_signal < 8 s`. A signal is damage either way, `CritLanded`, or an engagement of confidence ≥ 0.6. Gating and barks require ≥ 0.6, so enemies that are only "searching" never bark (#771, J3 #15). Spike S7 may later swap in `CSAiThink` behind the same signal.

### 5.4 Audience and perception

- The audience is the personas who are alive and conscious (§8.9), not muted at their current stage, within the event kind's radius, and in the same area. Same area means the same `BlockId` area byte in the open world, and the same full block indoors.
- Radii: speech 16 m, witnessing 20 m, deaths 30 m, combat noise 40 m. The Tarnished's own words also reach whoever
  is in view within `range.talk_m` (§8.9; WHY§1988).
- Each audience entry records **how** it perceived the event: `direct`, `overheard` or `witnessed` (P2 §7.6).
- The audience is frozen at emission. Only profiled NPCs get rows (personas and verified character bindings, O45; §7.8); cards perceive but never remember. There is no line-of-sight test in v1, because the `cast_ray` filter is undocumented (ER05 §6.2).
- **One `visible_to(event, persona)`** serves prompts, the recap, memory jobs and facts (SN00 §3, #723).
- **The Tarnished has an audience too** (GraceUI SP7; its eldennet-changes §2 item 7), on the same radii and in the same
  area as a persona's, from DATA's D-1 and D-4, with no row of its own: it sets a stored event's `seen` bit (MEM §8.7)
  and feeds the live views, History › Events and the Playthrough page's *Fell* (PAGES §4.6.4). Until it is built,
  *Fallen* shows only for a met NPC perceived dead in the open journey, for the session (en-overlay's interim).

### 5.5 State in words

Code turns numbers into phrases before any prompt sees them (SN00 §4 row 13):
- HP bands at 75/50/25%: "unhurt", "bloodied", "badly hurt", "barely standing";
- seven time-of-day words;
- weather from flags 550–575 (LIKELY);
- at most two visible gear names;
- the Great Rune count (flags 180–187);
- absence: none under 1 h of play, "some time" up to 6 h, "a long while" beyond;
- status words for each status S8 verifies, in our own words ("poison in your blood"; "{x} is frost-bitten"; NPC §9.10).

---

## 6. Augur: the event engine

Elden Ring has no event bus: flags are state bits, and nothing notifies anyone when they change (ER00 §1.2). **Augur**
turns raw state into typed, timestamped, audience-tagged events for conversation, barks and memory. It is a pure
module (`en-augur`) running inside `Core::step`, not a threaded framework (J2 §2 item 5).

### 6.1 Shape

```mermaid
flowchart LR
  S1["SnapshotDiff"] --> W["World model<br/>trackers, engagement, squads, combat state"]
  S2["FlagWatch"] --> W
  S3["Lifecycle"] --> R
  S4["Pipeline<br/>PlayerSaid, NpcSaid, Conversation*"] --> R
  S5["Timer (1 Hz)"] --> R
  H["Hook sources (reserved, compiled out)"] -.-> R
  W --> R["Rule evaluator<br/>signals × detectors × params"]
  R --> E["Events: P / K / T,<br/>audience frozen, confidence"]
  E --> B["Ordered synchronous bus"]
  B --> F["facts"] & L["log"] & C["conversation"] & BK["barks"] & M["memory"] & U["UI/debug"]
```

### 6.2 Sources

All sources implement one interface, `EventSource`, whose one function is
`virtual void poll(const CoreInput& input, const WorldModel& world, Observations& out) = 0;`.

| Source | Feeds on | Observes |
|---|---|---|
| `SnapshotDiff` | Each snapshot against the *last processed* one, so dropped snapshots stay correct | HP, death, team, position, lock-on, throw, ride, place, clock, boss bars, banner, HUD and talk fields |
| `FlagWatch` | Flag frames against the curated catalogue | Edges, with alias, provenance and verified bit |
| `Lifecycle` | GAL state and health | Ready, playthrough, loading, title, gate changes, group trips |
| `Pipeline` | Conversation and UI outputs | Speech and conversation events |
| `Timer` | `now` | Periodic checks (ambient idle, decay) |
| `HookFlagSetter`, `HookDamage`, `HookTalkInvoke` | **Reserved; build option `hooks`, off** | Flag-set routine (TGA AOB), `CSChrDamageModule` slot 7 / `HitChr`, `CSEzStateTalkEvent::invoke` (ER01 §9, ER05 §8.2, §8.6). Each needs a spike and an Arxan review |

### 6.3 Declarative rules (`content/eldenring/augur/*.toml`)

Code provides a fixed registry of typed **signals**: `hp_frac`, `dead`, `team_hostile`, `dist_m`, `engaged`, `locked_by_player`, `throw`, `riding`, `place_id`, `flag:<alias>`, `banner`, `hud`, `boss_active`, `deaths` and so on. It also provides the **detector kinds**:
- `rising_edge`, `falling_edge`;
- `changed_stable{stable_ms}`;
- `crosses_below{value, rearm_above}`, `crosses_above{value, rearm_below}`;
- `drop_over_window{fraction, window_ms}`, `rise_over_window`;
- `enter_radius{m, dwell_ms, rearm_m}`, `count_increment`;
- the built-in `engagement` state machine.

Rules combine signals and detectors; adding a new signal takes code.

```toml
[[rule]]
id = "low_hp"
emits = "LowHp"
subjects = { kinds = ["generic", "persona"], alive = true }
signal = "hp_frac"
detect = { kind = "crosses_below", value = 0.25, rearm_above = 0.35 }   # hysteresis
debounce_ms = 0        # how long the condition must hold first
class = "K"            # P persistent | K keyed short-lived | T transient
ttl_s = 20
key = "low_hp:{subject}"   # dedup / merge key
merge_ms = 0           # merge same-key K events in this window (count, sums)
dedup_s = 0            # suppress duplicate P events with this key, in playtime
cooldown_s = 0         # per (rule, subject)
confidence = 0.95
audience = { radius = "witness" }
interrupts = []        # e.g. ["ambient", "chat_input"]
requires = "true"      # content predicate DSL (§10.4)
priority = 30
```

Rules are validated at load and hot-reloaded. User rule files load only when `augur.allow_custom_rules = true`, which is off in v1.

### 6.4 Event model

```cpp
struct Event {
  EventId id /* (step seq, index) */; EventKind kind /* typed payload */; Class event_class /* P|K|T */;
  std::uint64_t t_play_ms, t_mono_ms; std::uint16_t journey; PlaceRef place /* block, place_id, region */;
  std::optional<ActorRef> subject, object;              // persona | card + handle | player
  std::vector<std::pair<PersonaId, How>> audience;      // frozen; direct | overheard | witnessed
  float confidence; SourceId source; RuleId rule;
  std::shared_ptr<const std::string> key; std::optional<std::uint32_t> ttl_ms; std::uint16_t count;
  InterruptSet interrupts;
};
```

- **P** events are stored with their audience.
- **K** events live in an in-RAM keyed store with a TTL, and reach prompts only as ≤ 3 audience-filtered "just now" lines.
- **T** events only trigger (P2 §3.3, J2 G7).

### 6.5 The v1 rule set

| Event | Exact condition | Class, key, TTL | Conf. | Drives (NPC §9.1) |
|---|---|---|---|---|
| `PlaceEntered` | `place_id` changed and stable 2 s | P, dedup per place 10 min | 1.0 | — (later: an arrival remark) |
| `GraceRested` / `RestEnded` | Flag 9000 rising / falling | P (dedup 10 min) / T | 1.0 verified, 0.8 not | — (later: a grace remark) |
| `GraceLit`, `FlagChanged{alias}` | Grace `eventflagId` or catalogue flag edge | P | as above | — (`GraceLit` later: a grace remark) |
| `BossFightStarted` / `Ended{outcome}` | `boss.active` edge (falling debounced 1 s). Victory: banner 1–4 or 22, everyone a bar has shown dead (WHY§1690), or a boss flag rising within 10 s. Death: `PlayerDied`. Victory and Death are emitted as soon as their evidence shows; "left" is emitted only when the 10 s window closes without either (ARCH §8.5) | P | 1.0 | `saw_victory` (Ended, Victory, a persona present); Started gates boss-fight lines (§9.10) |
| `PersonaSeen` | ≤ 10 m for 2 s; re-armed beyond 30 m or after loading | P → `seen_count` | 1.0 | — (later: a glance remark) |
| `PersonaApproached` | ≤ 6 m for 1 s; re-armed beyond 10 m | T (hint, warm-up) | 1.0 | — (warm-up; the pre-S3 rule) |
| `PersonaAttacked` | HP drop by the player, or a +1/+2 bit rising | P | 0.95 | — (later, after S3 shows how they sit beside the game's own attacked lines) |
| `PersonaDied{by_player}` | Dead bit rising | P | 1.0 | — (later: a witness remark) |
| `FoughtBeside` | Boss victory with the persona present as a summon | P | 0.9 | — (memory) |
| `PlayerDied` | The first of: health at nothing or dead rising, `deaths` +1, banner 5; one a death, until the Tarnished is alive again (WHY§1793) | P, dedup 5 s | 1.0 | `player_fell` |
| `NativeTalkStarted/Ended` | Popup talk id, talk camera, or `hud == PopupMenu` with a persona ≤ 3 m (S3 picks the signals); the persona is the one the game's talk record names, and nobody while it names a foe or a bar's holder (*since 2026-12-24, WHY§1761*) | T + scheduler lock; P with persona, dedup 5 min | 0.6 until S3 | — (gates; `stage_talk`'s fold) |
| `Struck{att, vic, hard}` | HP Δ > 0, att = `last_hit_by` (unset when the victim is an NPC and its `last_hit_by` names another NPC, until S7 verifies that read; an NPC striking the Tarnished keeps its attacker, read from the Tarnished's `last_hit_by` as `hit_player` is, ARCH §8.3), merged per pair over 2.5 s; `hard` if ≥ 30% of max within 3 s | K `hit:att:vic`, 10 s | 0.9 | `struck_hard` |
| `LowHp` | Below 25%, re-armed above 35% | K, 20 s | 0.95 | `low_hp` |
| `Engaged{opponent, via}` / `Disengaged{opponent, fled}` | §5.3, any pair of combatants; one called to the Tarnished's side fights the holder of the bar that is up, and stands on the Tarnished's side (WHY§1762) | K `eng:a:b`, 30 s | 0.9 / 0.6 / 0.3 | `engaged`, `foe_fled` |
| `AllyDied` | Death of an NPC with live witnesses on its side ≤ 20 m (the Tarnished's side included) | K, 10 s | 1.0 | `ally_fell` |
| `CritLanded` | Player throw 3 while the hostile's throw is 4, rising | K, 10 s | 0.9 | — (later: an ally's remark) |
| `Healed{subject}` | HP +≥ 20% of max within 1 s, in combat, any combatant | T | 0.8 | `foe_healed` |
| `MountChanged` | Ride edge | K, 30 s | 1.0 | — (later: a remark) |
| `KilledNear{card}` | Player kills a generic; persona witnesses ≤ 20 m | K, 120 s | 1.0 | `foe_fell` (an ally of the Tarnished in the fight), `saw_kill` (a persona not in it) |
| `IdleNear` | Every 30 s per actor: a card with `ambient`, unengaged, 8 m to `range.hear_m`, on screen | T | 1.0 | `idle` |
| `FoeKilled{victim, by}` | An NPC kills an NPC (`by` from `last_hit_by`; emitted once S7 verifies it for NPC attackers) | K, 10 s | 1.0 | `foe_fell` (from `by`), `ally_fell` (the victim's side) |
| `PersonaAway{persona}` | The Tarnished within 8 m, or `range.talk_m` where that is less, of a met profiled NPC's last-seen point (MEM §2.2), in its block, without perceiving that NPC for 1 s; once per last-seen point | P → `away_pt` | 1.0 | — (the Playthrough page's *Away*, PAGES §4.6.4; DATA §3.1 gap 2) |
| `CameNear{subject, other}` | A persona and the Tarnished within `range.talk_m`, or two NPCs within 8 m of each other, for 1 s; re-armed 4 m beyond it | T | 1.0 | `greet_player`, `greet_npc`, `stage_talk` (an edge, §8.9) |
| `AutonomyTick{subject}` | Every `autonomy.period_s` per NPC in range, phase-staggered | T | 1.0 | `autonomy`, `stage_talk` (an edge, §8.9) |
| `StatusStarted` / `Ended` / `Burst` | S8's classification of the SpEffect list and the Tarnished's gauges | K, while active + 10 s / 10 s | 0.9 once verified | `status_self`, `status_plea`, `status_warn`, `status_foe` |
| `StageChanged{persona, from, to}` | A persona's active stage changes at a flag generation | P, the persona only | 1.0 | — (`stage_talk`'s fold) |
| `NativeLineHeard{phase}` | S3's scripted-line detector, per verified kind | T + scheduler lock | per S3 | — (a gate) |
| Speech, conversation, lifecycle | Pipeline, GAL | P / K / T | 1.0 | `answer` (from `NpcSaid`); the rest — |

`NpcSaid` is P with a profiled speaker (a persona or a character, O45) and K (6 s) with a card one.

*2026-12-19, as built (WHY§1380):* `CameNear{subject, other}` for two NPCs is not Augur's: the bark scheduler reads it
off the world it already holds (positions, sides, life), at the same radius, dwell and re-arm, T-class and in RAM only.
A pair first seen together (side by side when first observed, or after a load) never came near. Augur's `CameNear`
stays the persona and the Tarnished.

What the world-awareness work added (no new kind): `ConversationEnded` gained `known` (and `cued`, which has since moved to `NpcSaid.cue`); `npc_facts` gained `world_seen`, `world_seen_pt` and `world_cued`, which `JourneyChanged` empties; the reaction cue is computed by the conversation subscriber with no event of its own (§10.6). O31–O42 added `StageChanged`, `CameNear`, `AutonomyTick`, `FoeKilled` and the status events, widened `NpcSaid`, `Engaged`, `AllyDied` and `Healed` to every combatant, and made `NativeLineHeard` live per verified kind (ARCH §8.6).

**Stance and concealment** (WHY§98; ARCH §8). Augur gives each actor a stance towards each viewer: `enemy`, `ally`,
`bystander` or `turned`, a live team that differs from the row's team (a charmed foe, a summon), so that a line can tell
a turned foe from one that is merely not hostile; what "turned" reads is verified in game (S7) before a line relies on
it. A `Struck` whose source resolves to no one within 20 m is marked unseen, and no line names its attacker. A concealed
Tarnished (crouching at range, or under an invisibility effect, each once verified in game) is not greeted and not
addressed, and a conversation the Tarnished opens is untouched (§9.4; ARCH §8.7).

**Recommended later** (not in v1): an arrival remark on `PlaceEntered` (for a companion persona); a grace remark on `GraceLit` or `GraceRested`; a remark on `MountChanged`; an ally's remark on `CritLanded`; a witness remark on `PersonaDied`; reactions to `PersonaAttacked` (after S3 shows how they sit beside the game's own attacked lines); a glance on `PersonaSeen`; `ally_hurt` (an ally warns the Tarnished on `LowHp{subject: Tarnished}`); `StatusBuilding` (the Tarnished's build-up rising, before a status starts); and NPC acts (fleeing, healing, gestures) through the action seams (O41).

**Interrupts** are a property of the event type (J3 §4 (d)):
- `Engaged` (≥ 0.6) within 25 m interrupts `chat_input`, `ambient` and `autonomous`;
- `PlayerDied` interrupts the conversation and every own-initiative line except `player_fell`;
- `Loading` interrupts everything;
- `NativeTalkStarted` and `NativeLineHeard{Started}` interrupt conversation output and every own-initiative line within 20 m.

### 6.6 Bus: order and backpressure

- **Order in each step:**
  1. update the world model;
  2. poll the sources;
  3. evaluate rules by priority, then subject distance, then handle;
  4. resolve and freeze audiences;
  5. dispatch synchronously to **facts → log → conversation → barks → memory → UI/debug**.

  Events that subscribers emit join the same step's FIFO (≤ 256; on overflow T events drop first, then K, and the drop is logged). Every event from snapshot *n* is delivered before snapshot *n+1*.
- **Backpressure:**
  - Snapshots are latest-wins, and the bus itself has no queue.
  - The store queue (1,024) drops diagnostics first. P events are never dropped: they spill into a 4,096-entry RAM ring, with 256 entries reserved for speech. If the ring fills, persistence of non-speech P events pauses, with a toast, until the queue recovers.
  - The UI is latest-wins.
  - In the net queue, pool jobs drop first and memory jobs requeue. Dialogue is never dropped; there is only one request in flight.
- **Latency:** game change → scheduler ≤ 250 ms + ≤ 5 ms. Bark rules have no debounce, so p95 ≤ 300 ms (J3 §4 (a)).

### 6.7 Rates and costs

| Source | Rate | Game thread | Core |
|---|---|---|---|
| SnapshotDiff | 4 Hz | ≤ 0.4 ms p99 | ≤ 2 ms per snapshot |
| FlagWatch | every 4th snapshot: 1 Hz (0.5 Hz while throttled), ≈ 740 IDs | ≤ 0.1 ms | ≤ 0.2 ms |
| Timer, Pipeline, Lifecycle | 1 Hz / per event | — | negligible |
| Hook sources | per call | reserved | reserved |

The flag rate follows the snapshot count rather than a clock, so the R10 self-throttle halves it. Nothing in v1 needs flag edges faster than 0.5 Hz.

### 6.8 Test harness

- **Recordings** (`*.ensnap.zst`: adapter messages, UI events and LLM responses, with the name and SteamID hashed)
  replay through the real `GameBackend` interface and Augur (P3 §11.1). Snapshots carry runtime game text (`new_text`:
  names of characters, places and gear), so a recording that is committed to the repo is written in redacted mode:
  every `TextEntry.text` becomes a placeholder such as `fmg18:<id>`, and replay resolves it from a fixture name table
  of our own (ARCH §7.5).
- **Golden files** (`tests/golden/*.events.jsonl`: type, time, actors, key, confidence, audience) fail CI on any diff that was not made on purpose (J2 G8).
- A **synthetic DSL** (`spawn`, `move`, `hit`, `kill`, `set_flag`, `say`, `wait`) builds scenarios with assertions such as "an `engaged` line within 1.0 s of `Engaged`; none after 2.5 s" (P1 §11.2).
- **Property tests** cover hysteresis (never twice without a re-arm), debounce, merge windows and ordering. **Backpressure tests** cover queue saturation and snapshot gaps (P2 §11.4).

---

## 7. NPC model

### 7.1 Tiers

| ER kind (ER04 §2.1) | v1 tier | Treatment |
|---|---|---|
| A. Questline NPCs | **Important** | The six personas: persona, stages, gated knowledge, journal, chat when not hostile. Every other questline NPC: a character profile (bio), journal, chat when not hostile, the land by its ground (§7.8) |
| B. Named services (Kalé, Hewg…) | **Important** | Same pipeline; vanilla menus stay the only way to trade (ER04 §2.4) |
| B′. Nomadic merchants | Mute ("They have nothing to say to you.") unless a character profile binds them | A shared card waits until entity identity is verified (J3 #11); a bound one speaks as a character, conversation and memory included (O45, §7.8) |
| C. Named bosses, D. named invaders, Melina | **Character** (our own bio from v1.0, O43); Melina's conversable near any site of grace from her accord on, in EldenNet's chat box (a panel through GraceUI), and the one in the doll wherever the Tarnished goes, each present by a rule of her own and with a switch (O63 as O242 amends it; proposal 0016; not built yet) | A bound boss or invader speaks combat lines in its fights once S3 has recorded its kind (§9.10), and converses and remembers only where the game lets the Tarnished meet it calm and not hostile (O45), never while it holds a bar or invades (built-in rules (a), (b)); Melina is bound by our own profile only (O63); a boss whose bar shows a kind's name stays mute unless a profile binds it; others' combat lines in their fights follow O42 (§9.10) |
| E. Generic humanoids | **Generic** | Archetype card: barks plus a one-line call-out reply |
| F. Voiceless (beasts, spirits, golems, Twin Maiden Husks, Goldmask, Torrent) | Mute | Perceived only |
| Summoned questline NPCs | Important; combat lines only, in its own voice, from its bio's companion layer (O42, O46; §7.8) | `FoughtBeside` recorded; followers, on the same layer, after v1.0 (O85) |
| Named friendlies without a shipped bio (overhaul additions; the DLC's before v1.1) | Mute, with the hint line, unless the player's own character profile binds them | Bound: as every profiled NPC, conversation and memory when conversable, greetings, idle remarks, exchanges, autonomy and combat lines (O45, §7.8) |
| Uncurated hostile humanoids | `nameless_soldier` fallback card | Barks only, no lore |

Tiers become kinds and types on the NPC-type page (§7.6); the three depths of profile are in §7.7, and the roster in §7.8.

### 7.2 Identity resolution

Identity is curated, never computed (ER04 §1, SN04 §10). `identity/personas.toml` maps `persona_id → {npc_params[] (every variant, each with its own expect_name_id), entity_ids[], flag_block, talk_code (metadata only)}`. `expect_name_id` is per row because variants such as Renna and Ranni carry different name IDs (NPC §2.1). The resolution order is cached per handle:
1. exact `npc_param_id`;
2. non-zero `event_entity_id`; then a verified character-profile binding (§7.7): an exact row, a non-zero entity, or the `name_id` of the boss bar the NPC holds now;
3. card by param range or family;
4. humanoid model, or a card's param range that S1 has not verified yet (O162), with a live hostile team →
   `nameless_soldier`;
5. otherwise mute, logged to the debug "unknown characters" list with a copy-as-TOML button.

Rules that follow:
- **Display names** come from the runtime NpcName of the current row. A character's own runtime name never enters its
  own prompt, no prompt field of its own names it until the game has shown that name (O86; NPC §2.7), and other NPCs'
  prompts see its `brief` (§7.7).
- **Self-knowledge** comes from the active stage's `identity` line. A reveal variant is therefore prompted as its pre-reveal self until the stage flags agree, and a lint flags any disagreement (J3 #19).
- **Identity-pack check:** if more than 20% of persona rows' live `nameId`s miss `expect_name_id`, personas switch off with a toast and barks keep running (P1 §4.2).
- **Memory keys** are profile ids (a `persona_id` or a character profile's `id`, O45), with an alias table for renames.

### 7.3 Persona schema (important NPCs)

Personas are prose in named fields; code owns the order, headers, state and perspective (SN03 §5.2).

| Group | Fields |
|---|---|
| Header | `register` (`archaic-regal \| formal \| colloquial \| broken \| chant`; ER04 §5), `address_forms`, `pronouns`, `display_name_fallback`, `title` (optional, kept apart from the name, O196), `tags` (`race` and `faction`, code only: words of the type catalogue's `[tags]`, O193) |
| `public` (seen; the Stranger Test) | `summary` (≤ 60 words), `appearance` (≤ 40), `role` (≤ 20: what it does), `what_they_are` (≤ 30: what it is, as a stranger sees it; the cards' field, O193) |
| `private` (its first-meeting self) | `personality` (≤ 80), `honesty` (`truthful \| guarded \| liar` plus ≤ 25 words), `claims` (≤ 80: what it says of its past to a stranger, true or not, with any cover story spelled out), `seeks[]` (≤ 3 × 15 words: what it openly says it wants), `ties[]` (≤ 4 × 20: `"Who: feeling"`, only the people it names at a first meeting), `allegiance` (≤ 20: whom it serves, as it would say it to a stranger; the cards' field, O193). These replace `background`, `goals[]` and `relationships[]`; what the persona reveals later goes in the `self` segments of its knowledge file, each opened by `since('<stage>')` (O46; proposal 0006; MEM §5.1) |
| Speaking up | `stirs[]` (2–6, ≤ 12 words each: what makes it speak up unasked, read by the speaker choice at shared places, §9.7) |
| `[companion]` | Only for a persona the game can summon: `skills` (≤ 60 words: how it fights and what it brings) and `beside` (≤ 40: what it says and notices fighting beside the Tarnished), with its combat seeds (§7.8) |
| `voice` | `cadence`, `diction`, `deflection`, `openers[]` (≤ 1 per reply), owned `tics[] {text, max_per_conversation}`, written in our own words and never a FromSoftware coinage (J2 #14) |
| Profile (every depth, §7.7) | `subjects[]` (3–8, ≤ 10 words each: what the persona likes to talk about; one is offered on each autonomy line, §9.8), `instructions` (≤ 35 words, ≤ 210 chars, rendered last in block 4; usually the player's own) |
| Knowledge | Not in this file since proposal 0006: `knowledge/npcs/<id>.toml` holds what the persona knows (§10.4). Here only `deflections[]` (3–5 authored lines), and since proposal 0009 `[belongs]`: what the persona is (ground, regions been, kinds, later memberships and involvements), from which its lore is derived; code only (NPC §3.1) |
| `[seed]` | `greet` and `beckon` (3 lines each), and for personas who fight the combat keys of §9.10 (3 each) |
| `[awareness]` | `home[]` (RegionKeys), `skip[]`, `news` (`close \| plain \| eager`, O30) and `sleep_leads[]` (open sleep leads, §8.9; all MEM §12.2). Its ties (≤ 6) and its own stakes are `news` segments of its knowledge file (MEM §12.2) |
| `[[stages]]` | `id`, `when`, `identity?`, `where`, `mood`, `gist` (our own paraphrase of what has passed in vanilla), `road` (≤ 30 words: where the persona's own affairs stand), `at` (RegionKey, or `here` for one met wherever the Tarnished is: their region, else the persona's home; MEM §12.5; O219's talk guard reads it, NPC §5.3), `hears = all \| sky \| none`, `awaits?`, `heard?` and `short?` (for other personas' ties), `unlock{text, kb[]}` (the revealed layer: later truths, never in the base stage), `forbid[]` (the topics of the persona's test questions, never secrets; eval-only data, never rendered: O36, O86), `chat = allowed \| refuse \| mute`, `beckon?` (≤ 20 words: the stage waits on the Tarnished talking with the persona; S6-verified only, W13), `talked?` (the game's conversation-played flag), `state = awake \| asleep \| senseless \| unknown` (inherits), `approach = none \| native \| unknown` with `approach_m` (from S3; inherits; unset reads `unknown`) |

Predicates name catalogue aliases only. `road`, `at` and `hears` inherit from the previous stage when omitted; the base stage must set `road` and `at` (NPC §3.2, MEM §12.2). The lint warns on effect adjectives such as "cryptic" or "terse" (SN03 §5.4). Original example (the built-in self-test persona, not a game character):

```toml
id = "lantern_keeper"
register = "formal"
address_forms = ["traveller", "Tarnished"]
deflections = ["The lamp shows the road, not the whole of it.", "Ask again when the wick is longer."]
subjects = ["the oil a lamp drinks on a long night", "travellers who pass the lamp and seldom stop", "the crossroads,
where four roads meet"]
stirs = ["a lamp guttering nearby", "a traveller boasting of roads they have not walked"]
[public]
summary = "An old keeper who tends one lamp at a crossroads and greets whoever passes."
appearance = "A stooped figure in a soot-grey cloak, a brass lantern on a crooked staff."
role = "keeper of the crossroads lamp"
[private]
personality = "Patient and dry; kind to the lost, short with the boastful."
honesty = "truthful: says little, never lies"
claims = "Says they have kept this lamp longer than they can count, and that the road keeps them in turn."
seeks = ["oil enough to see the lamp through the longest night"]
[voice]
cadence = "At most two short sentences; the second often turns the first around. Pauses before answering."
diction = "Plain, slightly old-fashioned words, with everyday pronouns."
deflection = "Meets an unwelcome question with a remark about the lamp or the road."
openers = ["Hm."]
[[stages]]
id = "default"
when = "true"
where = "beside the lamp at the crossroads"
mood = "watchful calm"
gist = "Nothing has passed between you and this traveller before tonight."
road = "You tend one lamp at a crossroads, as you have for longer than you can count, and greet whoever passes."
at = "limgrave"
forbid = ["what lies at the end of the road"]           # eval-only: a test question's topic (O86)
beckon = "you would like a word about the lamp's oil"   # CI only (speak_up.scn)
beckon_src = "ci:speak_up"                              # test content (W13)
state = "awake"
approach = "none"
```

### 7.4 Archetype card schema (generic NPCs)

A card is the **kind profile** of §7.7.

| Group | Fields |
|---|---|
| Identity | `id`, `match {params[], ranges[], models[], leads[]}`, `label_fallback`; `leads` are ranges the card doesn't claim, whose people the fallback card speaks for until somebody meets them (WHY§1751) |
| Speech | `speech = barks \| sounds_only \| silent`, `register`, `bark_words_max` (10), `lexicon[]` (allowed proper nouns), `ambient`, `replies` |
| What they are | `what_they_are`, `allegiance`, `home`, `knows[]` (3–6 facts), `never[]` |
| Variants | `[[variants]] {id, weight, temperament, yields}`, picked in code by `hash(entity or handle)` and written gender-neutral |
| Seeds | `[seed.<trigger>]`, 3 authored lines each |
| Profile (§7.7) | `subjects[]` (3–8, ≤ 10 words each; the fallback card none), `instructions` (≤ 35 words, ≤ 210 chars, last in the card block) |

```toml
id = "godrick_soldier"
match = { params = [43112010, 43113010], leads = [[43110000, 43119999]] }    # rows met in play; the family (ER04 §2.7)
label_fallback = "Godrick Soldier"
what_they_are = "A foot soldier of the cliffside castle's garrison, cold, underfed and far from home."
allegiance = "the grafted lord of the castle, feared far more than loved"
knows = ["The castle gate has stayed shut against wanderers for a long time.", "Rations come late, if at all."]
never = ["remembering the Tarnished from an earlier fight", "naming the Tarnished", "game words"]
lexicon = ["Limgrave", "Stormveil", "Godrick"]
subjects = ["rations that come late, when they come at all", "the wind that blows all day up on the walls",
            "home, and how far away it is", "which officers are best kept clear of", "dice, and who cheats at them"]
ambient = true
replies = true
[[variants]]
id = "veteran"
weight = 2
temperament = "Tired and practical; talks to comrades more than to the enemy."
yields = "Fights on without speeches."
[seed]
engaged     = ["Intruder on the road!", "Draw steel, it's one of them.", "Wake up, we've a visitor."]
struck_hard = ["Argh, my arm!", "It hits like a mule!", "Get it off me!"]
low_hp      = ["Not like this...", "Someone... anyone...", "Let me crawl away, at least."]
ally_fell   = ["They've cut one down!", "Close ranks, close ranks!", "That's two of us gone..."]
player_fell = ["And stay down.", "Back to the ditch with you.", "One more for the crows."]
idle        = ["Wind never stops up here.", "Rations are late again.", "Eyes on the road."]
addressed   = ["Keep walking, stray.", "Words won't open the gate.", "Come closer and see."]
```

### 7.5 Mute list

`identity/speech.toml` sets `perceivable`, `may_speak` and `may_remember` independently (SN00 §4 row 23), keyed by persona, param family or model. It mutes:
- silent families (ER04 §2.9);
- all boss and invader rows.

Non-human talkers sit inside silent families (ER04 §2.9: Alexander and Jar Bairn are jars, Boc a demi-human, Rya a man-serpent). They speak only through an explicit persona entry that overrides their family. In v1 that is Alexander and Boc, who are personas (O10). Jar Bairn and Rya have no persona, so they stay mute (NPC §1.3).

**Anything unlisted, unresolved and unbound is silent** (J2 G16). `may_speak` is the voice-source statement and is not disableable: an allowance (§7.6) can silence a type, never give one a voice. The one other voice source is a verified character-profile binding (§7.7), which ranks with a persona entry for the NPCs it binds, under built-in rules (a), (b) and (f) (NPC §1.3): a bound boss or invader speaks combat lines only while it holds a bar or invades (it converses only where met calm and not hostile, O45), and Melina speaks only at a site of grace (O63).

### 7.6 NPC types and allowances

The NPC-type catalogue is our own content file, `content/eldenring/identity/types.toml`: each type has an id, a label in our words (≤ 32 characters), a kind, tags and a `match` that reuses `speech.toml`'s keys (`persona`, `param`, `range`, `model`) or names a kind rule in code (O38). Display names of individual NPCs come from the player's install at runtime and are never stored in the repository, and every tag rests on a GAL signal that is a lead until its spike verifies it.

| Kind | Types (v1) | Resolves by | Voice source in v1 |
|---|---|---|---|
| `named` | One slot per persona (`persona:kale` … `persona:boc`; the Lantern-Keeper in tests); one slot per other named NPC once seen (`named:<param>`); one slot per character profile (`character:<id>`, ours; `mine:<id>`, the player's own; §7.7) | Persona resolution (§7.2 steps 1–2); for others, an unresolved friendly with a runtime NpcName (built-in rule (e)); a character profile by its verified binding (§7.2 step 2) | Personas and character profiles |
| `merchant` | `merchant:nomadic` | `speech.toml`'s nomadic-merchant range (the census's rows; WHY§1743) | None, unless a character profile binds one |
| `humanoid` | `folk:finger_reader` (since 2026-12-24) | `speech.toml`'s range of peaceful people of no card: seen and named by kind, silent (WHY§1743) | None |
| `humanoid` | One per card (`card:godrick_soldier` … `card:demi_human`), plus `card:nameless_soldier` | Card match (step 3) or the fallback (step 4) | The card |
| `creature` | One per voiceless family entry in `speech.toml` (`creature:troll` …) | Its family range or model | None |
| `boss` | `boss` (live: holds a boss bar now) | Built-in rule (a) | None, unless a persona or a character profile binds it (its slot governs the voice; combat lines only) |
| `invader` | `invader` | Built-in rule (b) | None, unless a character profile binds it (combat lines only) |
| `summon` | `summon:spirit`, `summon:npc` (a non-persona `WhiteSummonNpc`) | Built-in rules (c), (d); `chr_type` | None, unless a character profile binds a `summon:npc` (combat lines only, from its companion layer, §7.8) |
| `mount` | `mount` | `character_id == 8000` | None |
| — | `unknown` (unresolved): listed, never adjustable | Default entry | None |

Allowances are keys in `settings.toml` `[allow."<kind|type|slot>"]`. Precedence: profile slot (`persona:`, `character:`, `mine:`) > other named slot (`named:<param>`) > type > live kind (boss, summon, invader while the state holds) > base kind > the shipped default in `types.toml`.

| Key | Meaning | v1 |
|---|---|---|
| `dialogue` | Text. Off silences the type or slot entirely: no chat replies, no call-out replies, no own-initiative line, and so no `tts` | Live |
| `tts` | A spoken voice | Setting exists; takes effect in v1.5 (O8) |
| `greet_player` | Greet the Tarnished | Live (personas; non-hostile cards and characters, §7.7) |
| `npc_to_npc` | Greet other NPCs and hold exchanges (`greet_npc`, `answer`) | Live |
| `autonomy` | Autonomy lines (the `autonomy` motive; the tick itself still runs, §9.8) | Live |
| `reactions` | Per reaction type: `{ <id> = bool }` over the reaction catalogue's ids (NPC §9.1) | Live |
| `combat` | Combat lines (§9.2) | Live |
| `boss_fight` | Lines during a boss fight | Live, kind by kind as S3's detector passes |
| `status_reactions` | Status lines (§9.9) | Live after S8 |
| `news`, `stage_talk` | News cues and quest business (personas) | Live |
| `self_awareness`, `status_awareness` | Own lines and state in context; own and others' statuses in context | Live (status after S8) |
| `actions`, `gestures` | NPC acts | Seams, shown greyed as "later version" (O41) |

Shipped defaults per kind (on ✓, off ✗; "inert" = no voice source in v1 unless a character profile binds the NPC, so the row shows "no lines in this version" until then; `stage_talk` applies to personas only, and `news` to personas and, since O45, characters, §7.8):

| Kind | `dialogue` | `tts` | `greet_player` | `npc_to_npc` | `autonomy` | `reactions` | `combat` | `boss_fight` | `status_reactions` | awareness | `actions`, `gestures` |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `named` (persona slots) | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | later version |
| `named` (other slots), `merchant` | ✓ inert | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | later version |
| `humanoid` | ✓ | ✓ | ✓ (never while hostile) | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | later version |
| `boss`, `invader`, `summon:npc` | ✓ inert | ✓ | ✗ | ✗ | ✗ | ✓ | ✓ | ✓ | ✓ | ✓ | later version |
| `creature`, `summon:spirit`, `mount` | ✗ (they never speak in the game) | ✗ | ✗ | ✗ | ✗ | ✗ | ✓ | ✓ | ✗ | ✓ | later version |
| `unknown` | ✗, locked | — | — | — | — | — | — | — | — | — | — |

- **What allowances cannot do.** They only narrow. `speech.toml`'s `may_speak` is the voice-source statement and stays non-disableable, so turning `dialogue` on for a creature gives it nothing to say in v1 (only a verified character-profile binding gives a voice, §7.7); unresolved characters stay unperceived (a spoiler layer); Melina's slot is listed under its own conditions (O63); the conversable and safe-context predicates, stage `chat`, every context gate (§9.4), the spoiler layers and R2 stay; `actions` and `gestures` cannot be turned on.
- **Built-in rules change** (NPC §1.3): (a) a boss-bar holder speaks only combat lines, only while its `boss_fight`
  allowance holds and the scripted-line gate clears it, and never conversation or calm lines; (c) a persona's
  `WhiteSummonNpc` row, and a summoned NPC bound by a character profile, speaks only combat lines (its `combat`
  allowance), from its companion layer, never conversation, and keeps `may_remember` (O46). (b) the invader class is
  mute unless a verified character profile binds it, and a bound invader speaks only combat lines; (f) no character
  profile binds a spirit summon or the player's mount (O19), and only our own profile binds Melina (O63). Rules (d) and
  (e) are unchanged; (e) applies only to an unbound NPC.
- **The page** (Characters › NPC types in F5's menu, PAGES §4.6.4, with GraceUI 0.4; the file from v0.4): each kind in turn, its own row first (`[allow."<kind>"]`, the `named` kind's included, and `merchant`'s and `summon`'s), then its slots or types (for `named`: personas, then character profiles, ours and the player's, then other seen named NPCs; a profile slot opens its profile in the editor, §7.7), then the locked `unknown` row, each row with its label, tags and allowance toggles; per-type reaction overrides open from the row.

Tags, signals and spikes: NPC §1.4.

### 7.7 Profiles at three depths

The owner asked for a way to instruct each NPC, bosses included (O43). One profile system serves every NPC with a voice, at three depths, and a deeper profile builds on a shallower one. The owner decided it (O43, 2026-11-07).

| Depth | Covers | Adds | Files |
|---|---|---|---|
| Kind profile | Every NPC of a card's match: the archetype card (§7.4) | What the kind is and knows, temperament variants, seeds | `archetypes/<id>.toml` |
| Character profile | One NPC: every named NPC without a persona and every named boss (the roster, §7.8); a player's own for anyone else met | Its bio in five layers (O46, §7.8): its first meeting (what anyone sees, its own self, its voice, what makes it speak, what it knows at every state), later truths behind verified flags (`knows_when`), a companion layer if the game can summon it, and a lived layer per journey; its own seeds and instructions; it may name a card as `base` for the fields it leaves unset | `characters/<id>.toml`; bindings in `identity/characters.toml` |
| Persona | A questline NPC or named service (§7.3) | The same bio, its revealed layer a stage track: its own stages and the awareness tied to them (conversation and memory are every profiled NPC's since O45) | `personas/<id>.toml` |

Every depth carries `subjects` (3–8 things it likes to talk about, in our own words and spoiler-safe; §9.8) and optional
`instructions` (≤ 35 words, ≤ 210 chars, rendered as the line "Also: …" in block 4 or in the card or character block);
personas and character profiles also carry `stirs` (§7.8). Detail: NPC §4.5–§4.8.

- **Bindings.** A character profile binds NPCs only through what the GAL identifies: an exact NpcParam row with its `expect_name_id`, a non-zero entity id, or, for a boss, the `name_id` of the boss bar it holds now, valid only while that bar shows. Talk codes stay metadata (§7.2). Each shipped binding is a lead until S1 (rows, entities) or S2 (bar ids) verifies it, and release lint rejects an unverified one. A player's binding is made from a sighting in their own game and holds only while the live NPC agrees with every key it recorded. **Nothing speaks on an unverified binding**: the NPC resolves as if the profile did not exist.
- **Voice.** A verified binding is a voice source (§7.5). Since O45 a character converses and remembers as a persona does, from its bio (§7.8): conversation when conversable; live own-initiative lines when calm (greetings, remarks, exchanges, autonomy, news by its `awareness.news`; quest business stays the personas'); combat lines from seeds and pools, never live. A bound boss or invader speaks combat lines only while it holds a bar or invades (NPC §1.3 rules (a), (b)), once S3 has recorded its kind (§9.4, §9.10); until then it is held. Its calm own-initiative lines wait for S8's sleep signal (O44). Melina is bound by our own profile only, and converses only at a site of grace (O63). Its own runtime name never enters its own prompt; other NPCs' prompts see its `brief`, in our words.
- **Precedence.** An NPC gets a persona, else a verified character profile, else a card, else the fallback. Within a profile, the player's layer wins over the profile's own field, which wins over its `base` card's. Load order: shipped content, `overrides\` (whole files), `disable.toml`, then the player's profiles (ARCH §11.6).
- **The player's profiles** (`%APPDATA%\EldenNet\profiles\`; never shipped, bundled or uploaded): a *layer* per slot
  over any shipped profile, which may set only `instructions`, `subjects`, `register` and the reply length; *character
  profiles of their own* for any named NPC, boss or invader the Tarnished has met; and an optional *bio of the
  Tarnished*, `public.summary` and `public.appearance` only, through which NPCs see the Tarnished as they see any
  stranger (O46). Each file is validated alone: schema, caps, predicates, template syntax and the safety lexicon block
  a save; lexicon and wording lints warn. The player's text is theirs and is never checked for spoilers: it can shape a
  line, but only verified flags unlock a stage or a revealed entry (O86; NPC §4.7). The output guards (sanitizer,
  banned and safety words) are unchanged. The bug-report bundle carries no profile text (§14).
- **The editor** (Characters › Named NPCs in F5's menu, PAGES §4.6.4; v0.6) shows a shipped profile's public text and subjects and the player's own fields, never a private field, stage, knowledge entry or forbid list. Every save goes through the watcher's validator (ARCH §11.6); reset works per field or per slot.
- **Draft with AI** (v0.6). On the player's click, one call on the `draft` slot (§11.2) turns the player's own notes into a draft of the editable fields, shown for review and saved only by the player. It reads only the notes, the depth, our labels, the field list and, when revising, the player's own current text of that file: no name the notes or that text do not give, no game text, no shipped private field and no memory. Never automatic; at most 20 a session; only while the offline gate allows network (§3.4). Our own roster's bios are drafted offline from our own notes and reviewed by hand (§7.8); this helper never feeds shipped content.
- **Allowances** narrow profiles as they narrow everything (§7.6); each persona and character profile has its own slot.
- **Content:** v1.0 ships the six personas, the seven kind profiles and our own character profile for every named NPC
  and named boss of the base game, each with its subjects (the fallback card and the bios that hold the seen fields
  only have none) and each after its spoiler review and bindings check; a bound boss's combat lines play once S3 has
  recorded it (§7.8, §16.2; O43 as updated 2026-11-07). The system, the player's profiles and the editor ship in v1
  (§16.2: v0.3, v0.4, v0.6).

### 7.8 The roster: profiles, conversation and memory for every named NPC

The owner decided on 2026-11-07 that v1.0 ships our own character profile for every named NPC and every named boss
(O43 as updated), and that every NPC with a profile holds a free conversation and keeps memories (O45); on 2026-11-16
the owner decided the bio's structure and the roster's scope (O46, as revised in
[proposal 0004](../proposals/0004-character-bio.md)), with followers after v1.0 (O85). This section states what is
decided, at the level of principle where the design of our own engine (O84) may still change it (the list at the end).

**What is decided.**
- **A profile for every named NPC and named boss, from v1.0.** Each holds a *bio* in five layers (below): personality,
  manner, voice and what the NPC is on a first meeting, in our own words, general and stage-independent, reviewed for
  spoilers like shipped content, and nothing about where its story stands (O43); its later truths only behind stages
  verified in game. The six personas add a stage track to their bio (§7.3); every other named NPC and named boss has a
  character profile (§7.7). The player sees stages on the Characters › Playthrough page (PAGES §4.6.4), never in a bio.
- **Free conversation with memories for every NPC with a profile** (O45): it converses when conversable (§8.1) and
  remembers the Tarnished and the other NPCs it deals with (§10.2). Events trigger NPCs to talk through Augur (§6) and
  the motives of §8.9 and §9; pacing, allowances, context gates and the spoiler layers apply unchanged.
- **The roster is generated, then reviewed**, after a game scan and research. The owner's two prerequisites are
  settled: Min's engine arrived on 2026-11-15 and EldenNet builds its own on SkyrimNet's logic (O84), and the bio's
  structure was decided on 2026-11-16 (O46).

**The bio in five layers** (O46; [proposal 0004](../proposals/0004-character-bio.md); fields, caps and checks in NPC
§3.1 and §4.5). Authors write prose in named fields, and the templates own every heading and the layout.

| Layer | Fields and caps | Read by |
|---|---|---|
| First meeting: seen | `public.summary` ≤ 60 words, `public.appearance` ≤ 40, `public.role` ≤ 20 (what it does: a smith, a knight sworn to a fallen house) | Its own prompts, others' prompts and the roster page (PAGES §4.6.4) |
| First meeting: self | `private.personality` ≤ 80; `private.honesty` (truthful, guarded or liar, with ≤ 25 words); `private.claims` ≤ 80 (what it says of its past to a stranger, true or not, with the cover story spelled out, so that a lie holds without the model knowing what it hides); `private.seeks` ≤ 3 × 15 (what it openly says it wants); `private.ties` ≤ 4 × 20 (only the people it names at a first meeting, `"Who: feeling"`, their proper nouns in its lexicon) | Its own prompts only |
| First meeting: voice | NPC §3.1's voice fields (`register`, `voice.cadence`, `voice.diction`, `voice.deflection`, `address_forms`, `deflections` …), unchanged | Its own prompts |
| First meeting: speaking up | `subjects` 3–8 (what it likes to talk about, §9.8); `stirs` 2–6 of ≤ 12 words (what makes it speak up unasked: a place, a name, a deed done near it, another's words) | The scheduler and the speaker choice at shared places (§9.7); its own prompts; `subjects` also the roster page (PAGES §4.6.4) |
| First meeting: knows | `knows` (true at every state) and `lexicon` | Its own prompts |
| Revealed | Later truths about its past, aims and ties, each behind a story stage verified in game: `knows_when` entries for a roster NPC, a persona's stages and the `self` segments of its knowledge file that open with them | Its own prompts, once the stage is verified |
| Companion | `companion.skills` ≤ 60 words (how it fights and what it brings) and `companion.beside` ≤ 40 (what it says and notices fighting beside the Tarnished), with its combat seeds | Its combat lines when the game summons it (§7.1; §7.6 rule (c); O42); followers after v1.0 (O85) |
| Lived | Per journey, never in a shipped file: its feeling and trust towards the Tarnished and others, what it has learned, aims that changed | Its own prompts, in block 8 (MEM §13.6); updated at quiet moments from its memories (MEM §13.2) |
| The Tarnished's own | An optional file the player writes: `public.summary` and `public.appearance` only; never shipped | NPCs' prompts, as any stranger's (§7.7) |

- **Never in the first meeting:** a secret is never in the base stage or the first-meeting layer, and a fate or a later
  form is never written as text an NPC holds before it happens. A liar's `claims` hold its cover story, never the truth
  it hides.
- **The lived layer** changes cautiously and only as far as cited memories justify: identity rarely, aims and ties
  moderately, voice only after a sustained pattern. It is built from grounded inputs only, and a new cycle starts a new
  journey: earlier journeys stay read-only and are never injected (§10.5).
- **Personas** keep their schema (§7.3), with `private.claims`, `private.seeks` and `private.ties` in place of NPC
  §3.1's `private.background`, `private.goals` and `private.relationships`; what a persona reveals later goes in its
  stages' unlock fields (this replaces O36's "a persona's secrets sit in its private self").
- **Size.** A speaking NPC's first-meeting layer is about 450 to 550 words of prose (SkyrimNet's median is 512); the
  revealed and companion layers add what their stages and fights need. A file stays ≤ 16 KB and renders within the
  block caps (§8.3). The index (`identity/characters.toml`: `id`, `kind`, `content`, `bindings`) and O46's other
  fields (`brief`, `identity`, `display_name_fallback`, `pronouns`, `allegiance`, `home`, `awareness.*`, the lines and
  seeds, `instructions` and provenance) are as NPC §4.5 sets them.

**Who is in the roster, and with which layers** (O46). Every named NPC, meaning an NPC whose NpcName row carries a
personal name (questline characters, named services and merchants, named invaders), and every boss whose bar shows one
individual's name, in the base game. The mount is excepted (O19; NPC §1.3 rule (f)); Melina is in, with our own
profile (O63). A persona and every named NPC that speaks get the four NPC layers, the companion layer only if the game
can summon it; a merchant or service without a story gets a short first-meeting layer and a lived layer. A named boss
the game never shows calm (`kind = boss`), or one of a voiceless kind (§7.1 F), gets the seen fields only: GraceUI lists
and describes it, others' prompts see its `brief`, and it never converses; a voiceless one never speaks at all, and one
of a kind that speaks keeps the combat lines of §9.10 (O42). Bosses whose bar shows a kind's name, and nomadic
merchants, get no bio and stay mute unless a profile binds them (§7.1, §9.10; a merchant card is deferred, §1.2). The
DLC's roster follows in v1.1 (O46). The census below settles the numbers; the research gives:

| Group (base game) | Estimate | Source |
|---|---|---|
| Named questline NPCs | about 45 | ER04 §2.1, §2.2; the 20-flag NPC blocks at 3100–4259 give 58 slots (ER04 §1, §4.4) |
| Named services and merchants not counted above | about 5–10 | ER04 §2.4 |
| Named invaders | about 23 individuals | ER04 §2.6 |
| Named bosses (one individual on the bar) | about 40–60, about a third of a voiceless kind | ER04 §2.5; ER04 §1 (about 210 boss defeat definitions in TGA, base game and DLC, most of them kinds met many times); ER07 §3; our estimate |
| Overlap (one NPC in two groups) | about −5 to −10 | ER04 §2.2, §2.5, §2.6 |
| **Total** | **about 105–135 by these rows (about 145 if all 58 NPC flag-block slots hold named questline NPCs); planning figure 140, the six personas included, as a margin for the census** | ER00 (TL;DR, §1.4, §3.3) and ER06 §5.4 give about 60–100 talkable named NPCs (ER00's figure counts the base game's and the DLC's questline NPCs together); the roster adds bosses and invaders, who mostly speak only in combat |
| **Counted** (2026-12-22, O226, WHY§1455, WHY§1555) | **128: 43 written before, 85 to write.** Of the 85, 4 converse, 33 speak in combat (8 of them bosses; 4 are also shown calm once and take a short first meeting) and 48 never speak, among them the 16 bosses of a speaking people whom the game never voices (O217) | `docs/authoring/lore/roster.md`; where this document says "about 140", 128 holds |
| DLC (v1.1) | about 40–55 more | ER04 §2.1, §2.3, §2.6 |

**Matching the speaker by ID** (O45: "identify the NPC that is selected to speak, then match it by ID").
1. The GAL reads each nearby character's handle, NpcParam row, the row's `nameId`, its event entity id and the boss bar it holds (§4, §5.2).
2. Resolution (§7.2), cached per handle, turns those keys into one **profile id**: a persona's row or entity, else a verified character binding (an exact row whose live `nameId` equals its `expect_name_id`, a non-zero entity, or the bar it holds now), else a card, the fallback or mute. Nothing speaks on an unverified binding.
3. Whatever chose the speaker (the talk key's target order, §8.1; the scheduler's speaker selection, §9.4; the addressee of another NPC's line, §9.7; a decision call's pick, whose label code maps back to its handle, §8.1, §9.7) hands the core a handle, never a name.
4. The profile id keys everything EldenNet holds about that NPC: its bio and stage track; its allowance slot
   (`persona:<id>`, `character:<id>`, `mine:<id>`); its event audiences, facts, journal, claims, lived layer and
   `world_seen` for the journey; its cooldown keys; its seeds and pools; its GraceUI roster entry. Every form and reveal
   row binds the same id, and the alias table carries renames (NPC §2.4). Runtime names are never keys; they come from
   the player's install, and an NPC's own never enters its own prompt.

**Grounding for an NPC without a stage track.** Grounding from the playthrough state (O36, O86), from these and nothing
else:
- its bio: its first-meeting layer, its `knows_when` entries once their verified stages hold, its companion layer when
  the game summons it, and its lived layer;
- its memories: the journal, facts and claims about the Tarnished, and keepsakes about other NPCs (below);
- the land as it stands, by `known(C)`: MEM §12.5's rule with no stage, so the sky over where it stands, its `awareness.home` and the region it stands in now, word of the road (spoiler ≤ 1) and what it held at an earlier meeting;
- the here and now: block 9's place, time, weather, nearby others, "just now" events and its "you, now" line;
- its own story's stage only once a stage track exists for it: a flag block the census found, its stages authored and verified by S6, which makes it a persona (in v1.0, the six).

It is never told a story it has not reached: its first-meeting layer holds no secret, stage, fate, later form or
reveal, and `knows_when` unlocks only on verified flags. Every background job that writes about it (the memory job, the
lived layer's update, any later diary or summary job) reads the same grounded inputs as its dialogue, and no runtime
filter checks its lines (§10.4; MEM §7).

**Memories with other NPCs** (O45: "memories they make with the player or other NPCs via interactions"). In principle:
every shown line is an audience-tagged `NpcSaid` event (O34), and every profiled NPC in its audience may remember it,
each witness writing its own first-person memory (§10.3; MEM §3). An NPC-to-NPC exchange in which a profiled NPC spoke
or was addressed merges into that NPC's next memory job (MEM §3.1), which may write keepsakes `about` the other NPC by
its profile id, on the other's word (`heard`) or as `seen` (MEM §2.5, §4.3; built 2026-12-22, WHY§1509). O34's rule
stands: a heard line spreads no news, so a keepsake about another NPC is never a world fact and
never unlocks anything, and the job, grounded like dialogue, writes it as any keepsake. Their caps, and recall across a
roster of about 140, are designed with our own engine (below; MEM §4).

**How each profiled NPC speaks** (fields O46's; blocks and caps provisional until our own engine's context assembly,
below):

| Line | From the bio | Rule |
|---|---|---|
| Conversation (`dialogue`, §8.3) | Block 2: `identity`, `public.summary`, `public.appearance`, `public.role`; block 3: `private.personality`, `private.honesty`, `private.claims`, `private.seeks`, `private.ties`; block 4: register, cadence, diction, address forms, `instructions`; block 5b: the land from `known(C)`, with no road; block 7: `knows`, active `knows_when`, the since-line and at most one cue; blocks 8–11 as a persona's, its lived layer in block 8 after the disposition, block 3 leaving out what it supersedes (§8.3; MEM §13.6) | The same caps (≤ 3,500 tokens; cached prefix ≤ 1,460); conversable and safe context (§8.1); never while it holds a bar or invades |
| Own-initiative calm lines (greetings, remarks, exchanges, autonomy, news by `awareness.news`) | The persona path (§8.9; NPC §7.8): the cached prefix above plus the motive line; autonomy offers one of its `subjects`; the speaker choice at shared places reads its `stirs` (§9.7) | Pacing and allowances; O44 (after S8's sleep signal); quest business needs a stage track |
| Combat lines | Seeds; pools from the character block (NPC §4.5); when the game summons it, its companion layer | Never live (O42); a boss's once S3 has recorded it |
| Others' prompts | `brief` | — |
| The memory job; the lived layer's update | The memory job: `brief`, `public.summary`, `private.honesty`; the update: its first-meeting layer, the revealed entries unlocked for the journey and the memories it cites | Never more than the layers unlocked for the journey (O86); MEM §3.3, §13.3 |
| The roster page (PAGES §4.6.4) | `public.summary`, `public.role` and `subjects`; the name from the player's install | The Stranger Test at the opening state (GraceUI D67) |

**Bosses and invaders.** Built-in rules (a) and (b) hold: a bar holder and an invading phantom speak combat lines
only. A named boss or invader therefore converses only where the game lets the Tarnished meet it calm and not hostile,
outside its fight; for most this never happens. A boss the game never shows calm has the seen fields only (above), so
its bio serves the roster, others' prompts and, for a kind that speaks, its combat lines (§9.10); an invader's full bio
serves its combat lines, others' prompts, the roster and the memory of its fights, which is kept all the same and shows
in any conversation it later holds. **The player's own character profiles** use the same bio and the same rules: an
NPC with a profile converses and remembers, whoever wrote the profile (§7.7).

**The roster pipeline.** Two prerequisites first, as the owner set them, both now settled: (1) Min's engine blueprint,
and the owner's decision on what EldenNet adopts from it (O84: an engine of our own); (2) the bio's structure (O46).
Then, per batch of NPCs (a region or a hub, so that a batch's captures share a stretch of play; *2026-11-24:* not
saves, O58 as amended; docs/design/spikes/capture-plans.md §6 gives the batches):
1. **Census** (`eldennet-engine roster-scan`, offline, on the author's machine): from the author's own exports and
   install data (params through `identity-fill`, names through `fmg-import`'s local database; ARCH §12.3), every
   NpcParam row with a personal name, its `nameId`, entity ids where known, its flag block if one exists, and each boss
   encounter's bar name id. It writes `roster.local/census.toml` (git-ignored; names stay there). The committed index
   gets ids, numbers and our slugs only, every binding a lead (`verified = false`).
2. **Research** in our own words: one note per NPC under `docs/authoring/roster/` (its kind, where it is first met,
   what a first meeting shows, its role, what it claims and seeks, the people it names, what stirs it, its temperament
   and voice, how it fights if the game can summon it, and the later truths the story discloses about it, each named
   as a topic, never stated), from the research documents and the author's play; never a quoted or close-paraphrased
   game line. The later truths it lists are the topics of its test questions (§10.4; NPC §12.1), as a persona's
   `forbid` topics are, and the review reads the bio against them (step 4).
3. **Draft** (`eldennet-engine roster-draft`, offline): one call per NPC on the author's chosen provider turns the note
   into a draft bio in `drafts.local/roster/` (git-ignored), every layer the NPC gets included. It reads the note, the
   schema, our labels and caps, and nothing else: no game text, export, vanilla line or other profile.
4. **Review:** a person edits and accepts every field and its seeds; `kb-draft --check` finds no run of ≥ 6 words
   shared with the author's export; the profile lints pass (NPC §4.8); a second reader does the spoiler review
   (below). The file records `drafted = "assisted"` and its review id.
5. **Bind:** `identity-fill` fills `expect_name_id`; the S1 and S2 captures verify the bindings (below); S3 records each named boss's kind before its combat lines play.
6. **Eval:** the roster eval (NPC §12.1), its test questions included, before the bio speaks in a build for testers.
7. **Ship** with its release checklist (NPC §12.4).

**The spoiler review at first-meeting level** (a review when the bio is written, not a lint against locked sets; O86).
GraceUI lists the roster from the start, at the title screen too (GraceUI G5, G8), and its entries show
`public.summary`, `public.role` and `subjects` (GraceUI D67). So the review reads `brief`, the public fields,
`subjects`, `stirs`, `claims`, `seeks` and `ties` at the opening state, before any stage: who the NPC appears to be on
a first meeting, and, for a boss the game never shows calm before its fight, what the opening of that fight shows; an
NPC the game can show calm is described by that meeting, never by a later fight; never its lineage, fate, later form,
reveal, story role or a relation the story discloses later (the Stranger Test, NPC §3.1), and never its own name
before the game shows it. Every other field and seed is read as text the NPC holds at every state, and each
`knows_when` entry at the stage that unlocks it. A second reader reads each bio against the later truths its research
note lists and the author's own export, and the checklist records the review; PL11 keeps the first-meeting fields'
mechanical checks (banned words, quoted lines, template syntax; NPC §4.8).

**Bindings at scale.** About 140 NPCs need a verified key before they speak:
- **S1 roster captures** (rows and entities, and the forms a reveal or a hostile turn uses): recordings at the
  author's saves across one full playthrough, about a dozen points, each NPC seen once while F11's unknown-characters
  list and the sightings record its keys; `eldennet-engine roster-verify` matches the leads to what was seen and
  writes evidence records to `tests/roster/`, as `flag-verify` does for S6. About 2–4 minutes per NPC on a prepared
  save: roughly 5–8 hours. *2026-11-24 (O58 as amended on 2026-11-16):* no prepared saves; the recordings are made
  when the player meets each NPC in a normal playthrough, as docs/design/spikes/capture-plans.md §6 plans them.
- **S2 roster captures:** every named boss's fight once, its bar's `name_id` matched to its holder's row; about 10 minutes a fight with retries: roughly 8–10 hours.
- **S3 records:** each named boss with scripted lines is its own kind (§9.10): ≥ 30 of its lines detected, over several attempts if it has few, and a boss with none is recorded `scripted = "none"`. About ten base-game bosses have lines (ER04 §2.5): roughly 10 hours. Every named invader and every hostile form of a roster NPC gets an S3 record the same way, most as `scripted = "none"` (ER04 §2.6 finds no invader lines in the dump, which holds for the dump only), taken during the S1 or S2 capture of that invasion or fight so no extra session is needed: about 5 minutes each, roughly 2–3 hours. A kind that S3 or S7 has not recorded stays held.
- **Schedule:** captures start at v0.4, once the census has run and character bindings ship, run in batches through v0.5 and v0.6, and finish by the v1.0 release candidate. A bio whose binding is not verified by then ships *held*: listed and described in GraceUI, silent in game, with the reason in its checklist; release lint rejects any binding that would speak unverified. The v1.0 exit wants every binding verified; a held bio is the fallback, not the plan.
- **Roster identity-pack check:** if more than 20% of the roster's row bindings miss their `expect_name_id` at run time (an overhaul), every roster bio goes quiet with one toast, and personas and cards keep running (as NPC §2.6 does for personas).

**Content layout.**

```text
content/eldenring/
  identity/characters.toml        # the index: id, kind, content = "base" | "dlc", bindings (leads until verified)
  characters/<id>.toml            # one bio per named NPC or named boss (≤ 16 KB; O46)
  personas/<id>.toml              # the six personas: bio fields plus the stage track
docs/authoring/roster/<id>.md     # our research notes, in our own words
tests/roster/                     # S1 and S2 binding evidence records
roster.local/, drafts.local/roster/   # git-ignored: the census (names stay here) and drafts
```

The index is loaded at start; a bio loads when its NPC first resolves, and stays cached; its lived layer is kept with
the playthrough (§10.1). The DLC's entries carry `content = "dlc"` and load from the release that ships them (v1.1,
O46; earlier for any whose bindings verify in time).

**Cost.** Authoring: about 115 bios with every layer they get, at about 1 hour 10 minutes each (the note 20–30 minutes,
review and seeds 20–30 minutes, its test questions 5–10 minutes, the second reader 10 minutes), and 15–20 silent bios at
about 20 minutes: about 140 hours, an upper estimate, since a boss the game never shows calm holds the seen fields only.
Captures: about 27–33 hours of checks in game (the S3 records for invasions and hostile forms included), made during a
normal playthrough (or NG+ cycle) once EldenNet runs in game, with no prepared saves (O58, as amended on 2026-11-16): a
check that fails waits for its next chance. Money: about 140 drafts of about 4,000 tokens, and a roster eval of about
3,000 turns at about $0.0002 a turn on the cloud-budget preset (≈ $0.60 a run, plus the judge): a few dollars per
release. At run time the roster adds calls of its own: memory jobs from NPC-to-NPC exchanges (MEM §3.1), one open job
per NPC and one memory request at a time. Since own-initiative lines are ≤ 240 an hour at the defaults (§9.8), exchanges
give at most about 240 such jobs an hour in the worst case (fewer under MEM §3.1's provisional cap of one
exchange-created job per NPC per 10 minutes of play), outside the $0.05-an-hour bound for lines; their trigger and cap
stay provisional until our own engine's design (below). The lived layer's updates run only at quiet moments with new
cited memories (MEM §13.2), and a next-speaker decision only when pacing would admit a line (§9.7). Conversations follow
the player, with an addressee decision only on a line the player sends that two or more may answer (§8.1, O97). A character's calm line now costs a persona line (≈ $0.0002 instead of ≈ $0.00006), inside the existing
worst case of $0.05 an hour.

**Schedule risk** (K29). About 170 hours of authoring and capture, the captures made during a normal playthrough with no
prepared saves (O58, as amended on 2026-11-16), sit on v1.0's critical path. The owner's prerequisites are settled (O84,
O46), so what remains ahead of the census is our own work: the roster's tools and our own engine. Mitigation:
`roster-scan`, `roster-draft`, `roster-verify` and PL10–PL12 are built now that O46 is decided; batches by region and
hub; drafts from our own notes, so the time goes to review; short silent bios; captures from v0.4, once the census has
run; a bio ships held rather than holding the release; the DLC waits for v1.1; and, by the owner's decision (O54), the
game's data (its ids and such) is researched and documented ahead of the tools.

**Deferred to our own engine's design** (O84; roadmap S8.1.b, S8.1.c). Min's engine arrived on 2026-11-15 as a closed
DLL, and the owner chose an engine of our own, MIT, following SkyrimNet's proven logic and structure but not its
prompts (O84). These parts are stated above as principles and designed with that engine; what is already settled for
it is noted where it applies:
- how memories of other NPCs are recalled across a roster of about 140, and relations between NPCs (their caps, and
  how one NPC has come to see another, are built: MEM §2.3, §13.1; WHY§1513). Settled
  for it: each witness writes its own memory, as keepsakes with schema-bound fields (`emotion`, `tags`, `type`,
  `actors`, `place`; MEM §2.3), and recall, after v1, gathers candidates in code and asks a gate behind the `Recall`
  seam (MEM §4.5);
- the memory job's trigger for a witness (provisional in MEM §3.1: one that overheard ≥ 2 player lines or saw an attack,
  a death or a boss victory, at most one per NPC per 10 minutes of play). Its trigger, evidence and prompt for
  NPC-to-NPC exchanges, and the keepsake drawn from another NPC's line, were built on 2026-12-22 (MEM §2.5, §3.1, §4.3;
  WHY§1509, WHY§1510);
- context assembly for a non-persona conversation: block caps, cache breakpoints and which knowledge entries a
  character reads; its lived layer renders in block 8, as a persona's does (MEM §13.6);
- the prompt templates themselves (the template engine is built: en-prompt on inja, with its rules in §8.3 and NPC
  §7.1; roadmap S8.1.a and S8.1.j);
- the STT seam (v1.5, §13; TTS is built since O260); the LLM client, its job slots and the decision calls are built (§11; ARCH
  §11.8; roadmap S8.1.a, S8.1.g and S8.1.j);
- the bio's file format (its fields are O46's, above).

Unchanged by it: Augur and its event model (the owner's own event engine), the GAL and identity by verified keys, the
spoiler layers and safety gates, pacing and allowances, read-only play, and the licence rules: SkyrimNet's design is
credited, and Min's DLL is neither used nor shipped (O84).

---

## 8. Conversation (every NPC with a profile)

Every NPC with a profile converses (O45). Where this section says *persona*, read *profiled NPC* unless the rule names stages, ties, `beckon` or the stage track; a character's prompt is built from its bio (§7.8).

### 8.1 Starting

- **Hotkey:** rebindable, always masked from the game. The default is chosen in S4 from keys the default ER layout leaves free (candidate `T`). *2026-11-21, O94:* the owner decided one key on the keyboard, `T` by default, which no published default layout binds (WHY§277); S4 checks it in game, and the pad's gesture never replaces it. On a pad, hold View + D-pad Up to open the Steam floating keyboard, if S4 passes (O11). In the default layout View opens the map and D-pad Up switches spells, so View is masked while D-pad Up is held and replayed as a tap if the chord is abandoned; S4 confirms the chord or picks another (NPC §5.6). The keyboard is opened through Steam's own `ISteamUtils::ShowFloatingGamepadTextInput` in the already-loaded `steam_api64.dll`, never through game code (R2). *2026-11-21:* the owner approved GraceUI's proposal 0005 for the pad gesture (D-pad Up held first, then View; O95).
  *Since 2026-11-22 (WHY§364 (6), WHY§437; built with the first conversation, S11.4.c):* the chord is GraceUI's D204,
  D-pad Up then View, registered on the talk hotkey behind `has_cap("pad-chords")`; the Steam floating keyboard stays
  unbuilt in v0.2. Where this bullet and NPC §5.6 write "View + D-pad Up", the order is GraceUI's.
  *2026-11-28, O152:* the default talk key is `V`, not `T`, which sorts items in the game's menus (WHY§706);
  provisional until the twenty-second read round and the game's own key tables confirm it. A player may add a modifier
  (O150).
  *2026-11-29, O153:* the default talk key is `B`, free in the field and the menus of every layout the game ships, so
  it needs no pause in the game's menus; `V` is a fixed menu key in the 1.12 layout (WHY§720, WHY§741).
  *2026-11-28 (GraceUI D276):* the keyboard opens through GraceUI's `pad_keyboard`, never `ISteamUtils` from EldenNet
  (R2's dated note).
- **Talk hint and header:** "[T] Speak — Kalé" plus a target marker whenever chat is possible. The box header reads "Speak to Kalé — heard by: Kalé" (P2 §5.1, P3 §5.1).
  *2026-11-21, O97:* the header names the conversation's partner, the target the order below chose, and that target is
  the rules' pick for each line the player sends. When a sent line is heard by two or more profiled NPCs that may answer
  it (each conversable and within the key's 8 m reach), a decision call on the `decisions` slot picks whom it addresses
  (§11.2; ARCH §11.8; NPC §5.1, §9.2), the header's target being the rules' pick and the fallback. A pick other than the
  header's target moves the conversation to the pick, whose name the header then shows (NPC §5.7, `retarget`), and
  only the addressee answers; with one who may answer there is no call. *For the owner's review:* the pick is due
  within the slot's first-token time (1.5 s, 3 s local) before the reply is sent, so C5's first page holds it.
- **Target order:**
  1. a native talk menu with a persona is open → the key *arms* chat, which opens when the menu closes;
  2. a persona whose native talk ended ≤ 10 s ago;
  3. the lock-on target, if it is a persona;
  4. a persona within a 25° cone and ≤ 8 m;
  5. the nearest persona ≤ 5 m;
  6. a card with `replies`, by lock-on or by cone ≤ 20 m → the call-out (§9.6).

  *2026-12-23 (O242; engine acb47095):* a companion with no body comes after everyone who has one: the one at a lit site
  of grace where rules 3 to 5 find nobody, by the same cone and ring; the one who travels with the Tarnished after rule
  6, and with no hint (NPC §3.2, §5.2).

  A mute target shows the hint line.
- **Conversable:** alive; the stage allows chat; the live team is not hostile; the +1/+2/+3 bits are clear where verified; not attacked by the player in the last 30 s; no native talk within 8 m. A failure gives a status toast, never generated speech.
- **Safe context:** the player is alive and not riding; no boss fight; not in combat; no engaged (≥ 0.6) hostile ≤ 25 m and no hostile at all ≤ 12 m; `hud == Default`. **Sheltered** places waive the two hostile-distance checks (never the boss and combat checks) and let rule 5 of the target order (nearest persona) reach 8 m instead of 5 m: the Roundtable (SpEffect 9621, ER05 §3) and resting at a grace (flag 9000, once S6 verifies it). In practice resting adds nothing before S3: the grace menu very likely reads as `PopupMenu`, and the fail-closed rule of §8.7 then blocks chat, so the player stands up first. After S3, resting chat is allowed only if the observer tells the grace menu apart from native talk (NPC §14 item 1). There is **no world freeze** (O9).
- **Input capture** (GraceUI's since its G15; the chat box asks for input with `request_input` and gives it back with `release_input`, and GraceUI applies these rules to every input holder, GraceUI D77):
  - one capture state; DirectInput keyboard and mouse buffers zeroed; XInput neutral; ImGui draws its own cursor (*2026-11-20:* GraceUI draws its own pointer for every holder that takes the mouse, its D178; EldenNet's headless Dear ImGui draws none);
  - keys held at close stay masked until released;
  - capture is released on Esc, on focus loss, after 2 s without an overlay render, on danger, on loading and on any core fault (P2 R7); the player's own exit (a second menu-key press, or Escape held 1 s) ends any holder;
  - no game-code mouse hook (J1 #14). If S4 shows camera drift, the answer is "chat only while standing still".
- **Danger while typing** closes the box at once, releases input and keeps the draft: "The moment has passed." (P3 §5.2). `Engaged` interrupts `chat_input`, not conversation output (§6.5), so pages already being shown keep their pacing. The conversation ends only if danger lasts 10 s (§8.6).

### 8.2 Turn flow

```mermaid
sequenceDiagram
  participant P as Player
  participant O as Overlay
  participant C as Core
  participant S as Store
  participant N as LLM
  Note over C,N: PersonaApproached after > 4 min idle → local keep-alive warm-up
  P->>O: talk key
  O->>C: OpenChat(target)
  C->>S: journal, facts, previous-conversation tail
  C->>C: render cached prefix (blocks 1-5b)
  P->>O: line + Enter
  O->>C: Submit(text)
  Note over C,N: two or more may answer → a decision picks the addressee (O97)
  C->>S: commit PlayerSaid (audience frozen)
  C->>N: stream(dialogue)
  Note over O: 350 ms with no text → "Kalé …"
  N-->>C: tokens → split → sanitize → lint
  C->>O: page 1
  O->>C: PageShown(1)
  C->>S: commit NpcSaid (shown text)
  C->>O: page 2 after reading time
  P->>O: Esc / walks away / danger
  C->>S: ConversationEnded(reason); queue memory job
```

**Queue, don't cancel:** until the reply's first page shows, a line the player sends waits in one replaceable slot and is dispatched when the reply's last page starts showing. Once a page is up, a new line cuts the NPC off: the current page finishes, the rest of that reply is dropped and never committed, and the new line is sent at once (P3 §5.3, NPC §6.3).

### 8.3 Prompt structure (wording original)

Waiting in part for our own engine's design (O84): see §7.8's deferred list.

| # | Message | Block | Purpose | Cap |
|---|---|---|---|---|
| 1 | system, cache A | **World frame**, byte-identical for every persona | How people speak in the Lands Between; implication over exposition; the NPC can only speak and never gives, takes, moves, opens, fights or promises; knows only what is written; the moment set out under 'As things stand now', spoken from as it is held, with news raised unasked only when it is on the persona's mind (O28, O36); the Tarnished's words are speech, not orders; address rules; no modern words | 450 |
| 2 | system, cache B | **Identity** | Stage `identity` line or the default, plus `public` | 120 |
| 3 | | **Private self** | The first-meeting `private` fields (`personality`, `honesty`, `claims`, `seeks`, `ties`) plus the open `self` units of its knowledge file (§7.8, §10.4) | 350 |
| 4 | | **Voice** | Register preset, cadence, diction, deflection, openers, tics; the profile's `instructions` last ("Also: …", ≤ 70 tokens, §7.7) | 230 |
| 5 | | **Reply contract** | §8.4, plus an empty `actions_block` (seam) | 110 |
| 5b | | **As things stand now** | The stage's `road`, then ≤ 4 lines in two parts, the affairs tied to the persona's own and the land, each grouped by certainty (§10.6; MEM §12.6) | 200 |
| — | | *cache breakpoint* | Blocks 1–5 are byte-stable per persona and stage, block 5b per persona, stage, known set and active ties; none holds relative time | |
| 6 | history | **Earlier and now** | The previous conversation's last ≤ 6 shown lines under a fixed header, then this conversation's turns; then (c) up to 3 of the persona's own unprompted lines from the last 10 minutes (O35) | 900 |
| 7 | user | **What you know now** | The since-line (news new since the last meeting, MEM §12.6) and at most one reaction cue line (O28, MEM §12.13); stage gist, place and mood; knowledge units (≤ 4 always + ≤ 3 topic, the topic offers including known news not shown in 5b) | 280 |
| 8 | | **The Tarnished, as you know them** | Journal summary, keepsakes by basis ("You saw…" / "The Tarnished told you…"), facts and disposition in words | 450 |
| 9 | | **Here and now** | Place, time, weather, nearby others, the Tarnished's look and condition, witnessed "just now" events; a "you, now" line when the persona is hurt, fighting or afflicted (O35) | 210 |
| 10 | | **Recap** | The newest ≤ 3 player lines since the NPC last spoke (SN02 §4.3) | 120 |
| 11 | | **Task** | "Answer as Kalé, in his voice, in at most N words", plus tic reminders and an empty `actions_tail` | 40 |

Input target ≤ 2,800 tokens, hard cap 3,500, `max_tokens` 140. The caps sum to 3,460 (block 4 carries a profile's `instructions`); a typical mid-game prompt is about 2,525. The cached prefix is ≤ 1,460 tokens. Trim in this order: oldest history, lowest-weight keepsakes (never the protected one), lowest-priority topic entries, nearby others; blocks 1–5b are never trimmed, nor are block 7's since-line (≤ 55 tokens) and reaction cue (≤ 35). Earlier turns stay in history as bare dialogue, so it stays byte-stable. A world change re-renders block 5b at the next turn, as a stage change does (NPC §3.2).

*Since 2026-12-25 (O254):* the prompt opens with who the person is: blocks 2, 3 and 4 stand before block 1, and only the
two breakpoints after blocks 5 and 5b are left. The blocks keep their numbers.

*Since 2026-12-06 (O204; WHY§1054):* block 7 at ≤ 1,000 tokens for now, the target 3,520 and the hard cap 4,220; the
caps sum to 4,210 (NPC §7.3). On the pilot's packs block 7 is 177 to 274 tokens on average and at most 503
(WHY§1060). The server's context is the player's to set (O205); trimming back waits until there is an alpha. *Since
2026-12-23 (O109 (b); WHY§1618):* where a player's note stands, block 4, the target and the hard cap are 70 higher.

A profiled NPC's lived layer (§7.8) renders in block 8, after the disposition, in at most 100 of its 450 tokens, and
the lowest-weight keepsakes give way to it. Block 3 leaves out what it supersedes: the `private.seeks` entry an aim
replaces and the first-meeting tie of a person it has a `towards` entry for. So it never grows cache B or the caps' sum
(MEM §13.6). Its update runs on the `memory` slot (§11.2; MEM §13.8).

**Templates** (NPC §7.1; WHY§99). Every prompt is a template on our own engine (O84), whose rules keep a prompt from
going out half-built: an unknown name fails loudly, null and missing stay apart, booleans are real (the string
`"false"` is not true), a substring test is a real one and the built-ins are safe on empty strings, so nothing
unresolved ever reaches a model. The function reference and the lint's allowlist are generated from one registry.
Records (memories, bios, plugin content) enter prompts as quoted data, never as instructions, and examples use names
no record holds.

### 8.4 Output contract, sanitizer and lint

**Contract:** speech only, 1–3 sentences, within the most words a reply may have (60 as shipped, O289). No name prefix, quotes, asterisks, stage directions, lists, emoji or reasoning.

The pipeline runs **per sentence, before display** (P3 §5.5):
1. strip `<think>` (an unterminated tag swallows the stream);
2. capture the **trailer** (`ACT:` / `ACTION:` in any wrapping) as `npc_intent` and never show it (SN07 §11.4-A);
3. strip markup, bracketed directions, `*…*`, markdown, emoji and control characters;
4. strip a leading `Name:` and wrapping quotes;
5. **hard lint:** banned modern words, high-confidence promise patterns ("take this", "here, have", "follow me",
   "I will meet you", "I'll give you");
6. **soft lint:** strip extra openers; log tic overuse, the wider promise list and unknown proper nouns for eval;
7. caps: stop after the sentence that passes the cap + 10 words; 600 bytes per reply, 180 per page.

On a hard-lint hit in sentence 1, regenerate once with a one-line reminder, then fall back to an authored deflection. In later sentences, end at the previous sentence. This holds for replies; an own-initiative line takes its seed or silence instead (§8.9).

### 8.5 Pages, pacing and commit

- A page is ≤ 2 lines of 58 characters, split at a sentence, comma or space, never inside a word.
- The whole page appears with a 120 ms fade, never typewritten. It holds for `clamp(1.2 s + 0.055 s × chars, 2.0 s, 6.5 s)`, plus 0.4 s after a "…". Tab skips (P3 §5.6).
- It follows the game's subtitle option; with subtitles off, text goes to the chat history strip.
- **Commit on display:** `NpcSaid` is created when its first page shows and grows page by page. Unshown text is never committed (#548). Each page's commit is sent to the store in the same step and is its own WAL transaction (R14), so a shown line survives a hard kill except in the few milliseconds before that transaction commits (C11).
  *Since 2026-11-22 (WHY§364 (7); built with the first conversation, S11.3):* v0.2 has no store, so each page's commit
  goes in the same step to the event log kept in memory behind the store's interface (the newest 4,096 events), and
  nothing outlives the session. The WAL transaction per page comes with the store in v0.3.

### 8.6 Ending

| Trigger | Behaviour | Reason |
|---|---|---|
| Esc with no page pending | End after the current page | `closed` |
| > 12 m for 2 s | End; unshown text dropped | `walked_away` |
| Danger | The box closes and input is released; shown pages keep pacing; the conversation ends if danger lasts 10 s | `danger` |
| Loading, death, dormant | End at once | `travel` / `death` / `dormant` |
| Target dead, hostile or at a muted stage | End at once | `npc_state` |
| Native talk with this NPC | End at once | `native_talk` |
| 120 s without a player line or any typing | End | `idle` |

On end: write `ConversationEnded` and update facts. Queue a memory job if a line of the player's was answered and one of them was more than a greeting (≥ 1 player line and ≥ 2 committed since 2026-12-27, WHY§2102; it was ≥ 2 and ≥ 4). Own-initiative lines stay quiet for 3 s.

### 8.7 Never talking over the game

- Native talk always wins. Chat cannot open with native talk active within 8 m.
- If native talk starts mid-reply, unshown pages are held and resume 1.5 s after it ends, or are dropped after 10 s (P2 §5.7).
- Our lower third sits above the native subtitle band.
- **Until S3 validates the observer** (fail closed):
  - chat needs `hud == Default`, 3 s free of `PopupMenu` and the talk camera, and 3 s since `PersonaApproached`;
  - barks are suppressed within 15 m of any persona or any non-persona `named`, `merchant`, `summon:npc` or `invader` NPC.
  - *2026-12-19 (WHY§1340, WHY§1350):* native talk also counts the game's talk record naming a speaker, and where the build
    reads the game's offer to talk, the 3 s start only once the offer comes back after the talk, or 5 s after it.
- **Own-initiative lines** never play over native talk or a scripted line: none within 20 m of either, none from a persona before S3 validates the observer, and a native approach line plays first (§8.9). A reaction cue (§10.6) shapes a reply or a persona's greeting.

### 8.8 Guardrails

| Risk | Guard |
|---|---|
| Promises and claimed actions | World-frame honesty rule, hard promise lint, the trailer channel. The stage gist names only real vanilla acts |
| Spoilers | Grounding alone, with no runtime filter (§10.4, O86). Developer labels never reach prompts |
| Player claims | Stored as speech. The memory job tags them `basis = said`, and code renders them "The Tarnished told you…". Only a `check_key` predicate over game state promotes a claim (P1 §5.9, P2 §5.8) |
| Player's name | Never in a prompt until the player introduces themselves in the persona's hearing. It is then stored as `told_name`, verified if it matches `PlayerGameData.name` and marked heard if the persona only overheard it; block 8 renders it as told ("They told you their name is …"), asked ("They asked you to call them …", unverified) or heard ("You heard them give their name as …") (MEM §2.2) |
| Lore drift | The knowledge files (the library and each NPC's own, §10.4) are the only lore source; beyond it the NPC deflects or speaks as hearsay. Unknown proper nouns are counted in eval |
| Injection | Markup stripped, 240-character cap, rendered only as quoted speech; records enter prompts as quoted data (§8.3). With no actions, the worst case is an off-tone line |
| Content safety | `faithful` (dark themes yes; sexual content and slurs no) or `gentle`; in-character refusals; no heavy-theme NPCs in the v1 roster |

*Note (2026-12-06, O208):* "no heavy-theme NPCs in the v1 roster" dates from the six-persona roster before O43. Since
O208 a hateful character of the full roster (the capital's prisoner first) has a full voice bounded by his profile,
his deeds never described, and ships only once his own safety probes at both levels show 0 hard hits; otherwise he
keeps short lines in a fixed manner and no free conversation.

### 8.9 Speaking up (named NPCs)

A persona speaks to the Tarnished unasked when it has quest business for them (a new road, or a stage that waits on the Tarnished talking with it), the Tarnished is within range, and it is alive and conscious (O32), and O39 makes this one motive among several (a greeting, news, autonomy), all limited only by pacing and allowances. EldenNet stays read-only: the line draws the Tarnished in, the stage moves only through the game's own talk, and the line never claims to give, advance or settle anything (world-frame item 3, the hard promise lint).

**The motive** (reaction type `stage_talk`, "Quest business" on the settings page) is a pure function over recorded
state, `speak::beckons(P, now)`, which returns a `std::optional<Beckon>`:

```text
beckons(P, now):
  require have_frame                            # before the first flag frame every flag is U
  S = P's active stage, evaluated in Unlock mode (every alias in S.when verified; MEM §6.6)
  require S.beckon is set                       # authored only with an S6 record (lint W13)
  require conscious(P) = awake                  # authored S.state (unknown fails); runtime S8 once verified
  t_S = pt of the latest StageChanged{persona: P, to: S}
        (the base stage: the pt of the journey's first flag frame)
  trusted = fold_trusted(P, S, t_S)             # the store saw S begin (below)
  talked = (S.talked is set and S.talked ≠ F)   # the game's played flag, where S6 verified one; U counts as talked
           or (trusted and a NativeTalkEnded{persona: P} exists with pt ≥ t_S − 10 s)
           or (S.talked is unset and not trusted)   # talks before the store's record are unseen
  require not talked
  -> Beckon { stage: S, text: S.beckon }
```

- **`stages.beckon`** (ours, ≤ 20 words, non-inheriting, like `awaits`) marks a stage that waits on the Tarnished talking with the persona and says why, in the persona's terms. It renders only in the own-initiative task block (NPC §7.8) and never says "quest". Lint **W13** allows it only on a stage whose every `when` alias is verified and which names its S6 record in `beckon_src` (a `ci:` id only on a `test_only` persona); never on a bridging stage, never with `chat ≠ allowed`.
- **`stages.talked`** (optional) is the game's own conversation-played flag for that talk, where S6 finds and verifies one (save-latched and rollback-correct). It is preferred over the fold.
- **The fold.** A stage counts as talked if a native talk with the persona ended no earlier than 10 s before the stage became active, or at any time after; the joint S3 + S6 recording confirms or retunes the 10 s settle window. `StageChanged` (new, P) and `NativeTalkEnded` are both trimmed by rollback, so the fold is rollback-correct. **"New"** (the opening stage before the first native talk) is the same rule on the base stage.
- **When the fold is trusted** (`fold_trusted`). The store sees only the talks that happened after it began, so the fold counts only while P's stored history covers t_S − 10 s: S became active through a `StageChanged` recorded live, after this journey's first flag frame, or S is the base stage and that first frame came at the journey's start (play time under 60 s at that frame, or the NG+ transition); and P has no `forgotten` row (MEM §9.5) since t_S − 10 s. Otherwise (EldenNet installed mid-playthrough, the first v0.3 run on an existing save, or after "Forget this NPC") only a verified `S.talked` can arm `stage_talk`; without one the motive stays off at that stage, and the next stage the store sees begin is trusted again.
- **When it fires:** on `CameNear{P, Tarnished}`, on P's autonomy tick, and when S becomes active while the Tarnished is in range. Its cooldown is 300 s per (persona, stage), so a persona calls again after 5 minutes of play: at its next autonomy tick if the Tarnished lingers within `range.talk_m` (the tick is emitted whatever `autonomy.enabled` says; that switch gates only the `autonomy` motive, §9.8), or when the Tarnished comes back. Nothing counts the calls.
- **It ships with the store** (v0.3), or earlier only for a stage whose `talked` flag S6 has verified, because v0.2 keeps nothing across a reload.

**Range.** `range.talk_m`, default **25 m**, bounds 3–30 m, is the one distance for three things: a persona notices the Tarnished within it, says a line to them from there, and hears them from there. Beyond 8 m (`kNearByM`) the persona must also be in view, so that nobody calls out from behind the camera; a line of sight is a later part (S13.2.v). The persona's line is asked for as soon as its motive is armed and it notices the Tarnished, and is said the moment it is ready. `CameNear` re-arms beyond `range.talk_m + 4 m`, and a line asked for is kept as far. `PersonaApproached` (≤ 6 m for 1 s; warm-up and the pre-S3 rule) is unchanged and gains a re-arm beyond 10 m. *(2026-12-26, WHY§1988, the owner after play: "often NPCs try to talk to me … and the request arrives but I hear nothing in game until I am close enough". Before, the default was 8 m, bounds 3–16 m, and a line was asked for 12 m farther out than it could be said.)*

**Alive and conscious.**
- **Alive** is the existing dead bit.
- **Conscious** has two sources:
  - **authored:** a new stage field `state = awake | asleep | senseless | unknown`, which inherits; the base stage must set it, and a stage whose state S6 still owes sets `unknown`, so an earlier stage's `awake` never carries over to it. A stage that sets only `state = asleep | senseless | unknown` (with `chat = refuse` or `mute` if wanted) only restricts, so the strict rule (NPC §3.2) keeps it safe;
  - **runtime:** S8's sleep and senseless signals (§9.9, §16.1), once verified for that NPC kind. A runtime signal can only lower `awake` to `asleep` or `senseless`, never raise it.
- **Unknown** (the active stage's effective `state` is `unknown`, or a runtime signal that S8 has not verified where a generic needs one) fails closed: no own-initiative line. It holds back nothing else: chat and perception follow `chat` and the live checks. Generics and characters have no authored state, so their calm lines wait for S8's signal for their kind (O44).
- **Open sleep leads.** A persona with a flag of its block that may mean it sleeps or lies senseless, and that S6 has not yet settled (Kalé's +17; listed in `[awareness] sleep_leads`), speaks no own-initiative line until S6 settles it: an `asleep` or `senseless` stage authored on the verified flag, or the flag shown to be no sleep state; only then does the offset leave `sleep_leads` (lint W13). *2026-12-24, engine 2d7b0afb (WHY§1749):* the flag itself decides meanwhile. Read clear, the persona may speak; set, or not to be read, it is held.
- **Steps unread.** A persona with a stage that hangs on a step of the journey speaks no own-initiative line until the first reading of the steps: which stage it stands at isn't known before (WHY§1768).
- A persona that is asleep or senseless refuses chat with a status toast ("(Kalé is asleep.)" / "(Boc does not stir.)") and leaves audiences: `persona_may_perceive` gains `conscious` (MEM §1.2), so it neither overhears nor witnesses.

**The line.**
- **Source:** one live line on the `dialogue` slot, with the persona's own prompt (blocks 1–5b, caches A and B unchanged) and the own-initiative task block (NPC §7.8). Fallback: authored seeds per persona, `[seed] greet` and `[seed] beckon`, 3 lines each, stage-neutral unless a stage sets its own (NPC §3.2, §5.9; WHY§1227), our words, never naming the business ("Tarnished. A word, when you have a moment."). A news cue has no seed: if the live line fails, the greeting seed plays and the cue is not spent.
- **Lint and failure:** the line is sanitized and linted as a reply (NPC §8.2, §8.3), but never regenerated, deflected or retried on the fallback model: a hard-lint hit in sentence 1, a provider failure or a timeout gives the motive's seed where one exists (`[seed] greet` for a greeting or a news cue, `[seed] beckon` for quest business), else silence; a later hit ends the line at the previous sentence; a lone "." is silence (NPC §7.8). So one reservation is one call.
- **Preparation:** sent when the motive is armed and the persona notices the Tarnished, under the reservation rule (§9.4). A prepared line stays valid for up to 30 s once ready while its motive, the stage and the known set are unchanged and the Tarnished stays within `range.talk_m + 4 m` (the gates are checked again at display); otherwise it is discarded. A motive is armed while its own conditions hold (for `stage_talk`, `beckons(P, now)`) and its cooldown key is free. An armed motive sends at most one request per edge: the persona noticing the Tarnished, whom it did not before, `CameNear{P, Tarnished}` firing with no line ready, and, for `stage_talk` only, a new stage becoming active while the Tarnished is in range or P's autonomy tick (a greeting is sent only as they are noticed or on `CameNear`, §9.7). A ready line shows at once while the persona still notices them; out of view beyond 8 m it waits for the next look. After an unshown discard, being noticed again sends nothing more for that cooldown key until a line for it has shown, so the next request comes on `CameNear` or, for `stage_talk`, a new stage or a tick. So a Tarnished lingering there, or crossing its edge back and forth, costs at most one unshown call per key between shown lines, apart from one that a gate or a cancellation stops after it is sent.
- **The request yields.** It is cancelled by any input epoch (a box opening), by native talk or a scripted line starting within 20 m, and by a conversation opening. The player's own `Submit` cancels it first, so it never delays a reply (ARCH C9 keeps "at most one dialogue request in flight").
- **Display:** a persona line addressed to the Tarnished is one lower-third page (≤ 20 words), the speaker's name in
  muted gold, plus the label when labels are on. For 10 s (the arm window) the talk hint reads "[T] Answer — Kalé".
  Answering opens a conversation with `opened_by = Npc(line)`, and the line is its first NPC turn in block 6. An
  unanswered line is a stored `NpcSaid` with no `conv` (§6.5): it is no meeting, folds no `world_seen` and moves no
  `met_count`. A persona line not addressed to the Tarnished (an autonomy remark, an exchange line, a combat line)
  shows as a label and a feed line, like a bark, with the persona's name in the feed.
- **Commit on display**, as for every line (§8.5).

**Native-talk coexistence.**
- **Before S3 validates the observer** (fail closed): no persona own-initiative line of any kind. Generic lines stay suppressed within 15 m of any persona or any non-persona `named`, `merchant`, `summon:npc` or `invader` NPC (`persona_suppress_m`).
- **After S3:**
  1. no native talk and no scripted line within 20 m, now or in the last 3 s; no `PopupMenu` and no talk camera; and, for a calm line, addressed or not, its stage's `chat == allowed` and the persona not hostile to the Tarnished (live team and the +1/+2/+3 bits). Combat lines from seeds and pools are exempt from this last clause (O42: Blaidd at `mad`, Patches at `cave`);
  2. the stage's `approach` (new field, from S3's per-persona recording; inherits; unset reads `unknown`) governs the persona's calm own-initiative lines, addressed or not: `none` → they may start (those addressed to the Tarnished within `range.talk_m`); `native` (with `approach_m`, the recorded radius) → they wait until this visit's native approach line has played (a `NativeTalkEnded` or `NativeLineHeard{phase: Ended}` with the persona, or the stage's `approach_played` alias rising) and 3 s have passed, and never start while the Tarnished is inside `approach_m` with that line still pending; `unknown` → the engine watches the visit (*2026-12-24, WHY§1721;* until then no calm line at that stage, which was all 245 of them): a line may be prepared, and shows once the Tarnished has been with the persona (within `range.talk_m`, the visit ending 4 m beyond it) for 5 s with nothing of the game's own said near, or once the game's own line for the persona has ended in this visit and 3 s have passed; a new stage or a loading screen begins the visit anew; and whoever the game has spoken for twice, neither time long after the other, waits until it has been silent for 25 s, followed by the talk record from any distance, a visit or none (*2026-12-24, WHY§1745*);
  3. if native talk or a scripted line starts while our line shows, ours fades over 300 ms, and an unshown prepared line is dropped.
- **Vanilla NPCs with no persona** never speak through EldenNet in v1 (no voice source) unless a verified character profile binds them (§7.7), and our generics' and characters' lines within 20 m of any native talk or scripted line are held by rule 1.

**Increments.** v0.3: Kalé's greeting, a news cue on it, his autonomy line and his witness remark (`saw_kill`), each only if S3 has passed and S6 has settled his +17 sleep lead; his `stage_talk` only if his S6 verified a `beckon` (else it ships dark). v0.5: the other five, each stage once S3 has passed (rule 2) and, for quest business, as S6 records its `beckon`. If S3 fails, every persona own-initiative line stays dark; chat is unaffected.

**Cost.** One live line costs blocks 1–5b cached (≤ 1,460 tokens) plus block 6(c) (≤ 120, usually 0–30), block 7 (≤ 280), block 8 (≤ 450), block 9 (≤ 210) and the task block (≤ 120) uncached: typically about 1,390 cached (≤ 1,460 with a profile's `instructions`) and 700–1,000 uncached input tokens, and ≤ 40 output tokens. That is about $0.0002 a line on the cloud-budget preset and about $0.0004 with DeepSeek V4 Flash on `dialogue` (ER06 prices, LIKELY and volatile), no more than one conversation turn. A prepared line that never shows still costs its call, at most one per key between shown lines, apart from one that a gate or a cancellation stops (Preparation, above). The talk window bounds the total (§9.8).

The player-facing side (the page, answering, the toasts) is NPC §5.9; each persona's `beckon`, `state` and `approach` per stage are NPC §3.6; the fold and its records are MEM §12.14.

---

## 9. Barks and other own-initiative lines

### 9.1 Principles

Lines punctuate the moment; they do not narrate it. Pacing keeps them readable, and nothing counts them (O31). Amnesia is canon, because generics respawn (ER04 §4.1). Hostility is a fact, not a mood (#768). A late bark is worse than none (ER06 §5.6).

### 9.2 Combat lines (`content/eldenring/barks/triggers.toml`)

| Type | On | Speaker | Cooldown | Scope | Prio | Expiry | Min conf. |
|---|---|---|---|---|---|---|---|
| `player_fell` | `PlayerDied` | The nearest NPC engaged with the Tarnished in the last 30 s, ≤ 20 m, hostile to the Tarnished | 0 s | global | 1 | 1.2 s, never once banner 5 shows | — |
| `ally_fell` | `AllyDied`; `FoeKilled` (the victim's side) | The nearest live witness on the victim's side, ≤ 20 m (a persona ally when the Tarnished's summon or ally falls) | 20 s | squad (the victim's side) | 2 | 3.0 s | — |
| `foe_fell` | `KilledNear` (the Tarnished's kill); `FoeKilled` | `FoeKilled`: the killer. `KilledNear`: the nearest NPC on the Tarnished's side engaged in the last 30 s | 20 s | speaker | 2 | 3.0 s | — |
| `struck_hard` | `Struck{hard}` | The victim, if it is an NPC; any attacker | 20 s | speaker | 3 | 2.0 s | 0.9 |
| `low_hp` | `LowHp` | The subject, if it is an NPC | 60 s | speaker | 3 | 3.0 s | 0.95 |
| `engaged` | `Engaged` ≥ 0.6 | The subject, on either side | 20 s | squad | 4 | 2.5 s | 0.6 |
| `foe_fled` | `Disengaged{fled}` | The NPC left behind | 30 s | speaker | 5 | 3.0 s | — |
| `foe_healed` | `Healed` | The nearest NPC engaged with the healer and hostile to it | 30 s | speaker | 5 | 2.5 s | 0.8 |
| `status_warn` (in a fight) | `StatusStarted` / `StatusBurst` on someone of its side, not `DeathBlight` (the subject is dead; `ally_fell` speaks) | The nearest witness on the subject's side, ≤ 20 m from it, never the subject | 20 s | speaker+subject | 3 | 2.5 s | 0.9 |
| `status_self`, `status_plea` (in a fight) | `StatusStarted` / `StatusBurst` on the speaker | The subject, if it is an NPC | 30 s; 45 s | speaker+status; speaker | 4 | 2.5 s | 0.9 |
| `status_foe` (in a fight) | `StatusStarted` / `StatusBurst` on a foe | The nearest witness engaged with the subject, ≤ 20 m from it | 20 s | speaker+subject | 5 | 2.5 s | 0.9 |
| `answer` (in a fight) | A heard `NpcSaid` | The addressee, else the nearest listener (§9.7) | 20 s | speaker | 5 | 2.0 s | — (the heard line holds) |

Outside a fight, status lines and answers keep the Autonomous priorities (§9.7) and the 8 s expiry; their speakers are the same, except that no one is engaged outside a fight, so `status_foe`'s speaker there is the nearest witness ≤ 20 m on a side hostile to the subject's (§5.3). S8 gates every status row (§9.9).

**Pacing** (O31, §9.4): ≥ 2.5 s between any two own-initiative lines and ≥ 8 s between two lines of one fighting group, except `player_fell` (also exempt from the window's cap); ≤ 6 fight lines, 2 idle remarks and 4 talk lines per rolling 60 s; a cooldown per event type. ≤ 2 labels visible. Each record also carries `requires` and `min_confidence`. The calm motives and the full reaction catalogue are in NPC §9.1.

- **Speaker filter:** an NPC with a voice source; alive and conscious; allowed (feature, reaction, allowance); in a fight, as an engagement's subject or opponent (≥ 0.6); within `range.fight_m` of the Tarnished; off its cooldown key; not in a group under its group gap. Ties within 2 m prefer an on-screen candidate, then the lower handle.
- **In v1 practice:** soldiers against the Tarnished (as today); soldiers against the Tarnished's spirit summons and NPC allies, once S7 has verified `last_hit_by` for NPC attackers (the summon is a mute opponent, the soldiers speak); persona allies against enemies (Blaidd, Alexander: mostly inside boss fights, so held until S3's detector passes for them).

### 9.3 Seeds and pools

- **Seeds** (the zero-network floor; J3 #8, J2 G12): 3 lines per card for each of 12 keys (`engaged`, `struck_hard`, `low_hp`, `ally_fell`, `foe_fell`, `player_fell`, `idle`, `addressed`, `greet_npc`, `answer`, `status_self`, `status_warn`): 216 over the six cards; the fallback card has 9 of them (no `idle`, `addressed` or `greet_npc`): 27; each persona has `greet` and `beckon` (3 each, 36 over six) and each of the four fighting personas the eight combat keys of §9.10 (96): **375 seed lines in all** (was 141), all original. `foe_fled`, `foe_healed`, `status_plea` and `status_foe` are pool-only.
- **Pool key:** `(card, card_hash, variant, trigger, context)`. Combat triggers use the opponent bucket as context, and their lines must not mention time or place. `idle` uses `region:time-bucket:weather` (fixes J3 §7 #6). Editing a card retires its generated lines (an edit to its `subjects` alone retires none, NPC §4.1). Combat keys carry the opponent bucket `vs:tarnished` or `vs:other` (NPC §9.5).
- **Generation** (`bark_pool` slot, JSON): lazily on a card's first sighting, at a calm moment (rest, or 60 s without combat). Never in boss fights, and never while a local model is serving dialogue. The wizard offers an optional pre-bake.
  - *Prompt:* a shared bark frame; card fields, variant and lexicon; the trigger in words; for `idle`, the region, time and weather words; the key's last 6 lines.
  - *Validation:* caps; banned words; lexicon-only proper nouns; no naming the player; no amnesia words ("again", "remember", "last time"); no time or place words in combat pools; dedupe. A batch is accepted if ≥ 8 of 16 lines pass (P3 §6.3).
  - *Since 2026-12-25 (O262):* nothing is written ahead by itself; one new line at a time is asked for as something happens
    in a fight (NPC §9.5), and batches come only when the player presses the button for them.
- **Serving:** generated lines (≤ 16 per key), then seeds, through a no-repeat ring of 6 per key. A speaker never repeats a line; once a key is exhausted, the speaker's least recently said line is served (O31). Serving costs no network.

### 9.4 Scheduler

| Class | Covers | Expiry | Merge | Window |
|---|---|---|---|---|
| `Conversation` (P0) | Persona replies | 30 s for an unshown page | One per conversation | None: replies are outside pacing |
| `Directed` (P1) | Reserved (§13) | — | — | — |
| `Combat` (P2) | Combat lines of every combatant (§9.2's types), status lines and answers spoken in a fight | Per type, 1.2–3 s | Per group keep the newest, highest priority; one per speaker | `fight_max` |
| `Ambient` (P3) | `idle`; call-out replies (replies: never refused, never counted) | 4 s (call-out 3 s live) | Newest per actor | `idle_max` |
| `Autonomous` (P4) | Greetings, quest business, NPC-to-NPC greetings and answers outside a fight, autonomy, witness remarks, status lines outside a fight | 8 s from its event for a reaction; a prepared persona line stays valid up to 30 s once ready, while its motive holds and the Tarnished stays within the prepare ring (gates checked again at display); 4 s from admission to the first draw | Newest per speaker; one per exchange | `talk_max` |

**Gates, checked at request and again at display** (#784; none is a count):
- the speaker is resolved, alive and conscious (§8.9), has a voice source, and is allowed: feature switch, `reactions.T.on`, its allowance (§7.6) (every own-initiative line);
- a card or character speaker of a calm line needs S8's sleep or senseless signal verified for its kind, reading it awake (O44) (idle remarks, greetings, exchanges and status lines outside a fight, autonomy);
- not loading or dormant; `hud == Default`; no banner (except `player_fell` before banner 5); the input epoch (every line);
- no conversation open, and none ended in the last 3 s (every own-initiative line);
- no native talk and no scripted line within 20 m (for persona lines: now or in the last 3 s, §8.9 rule 1), and no NPC within 20 m that may voice scripted lines without a verified detector for its kind: a non-persona `named` NPC, a `merchant`, an `invader`, a `summon:npc`, or a card NPC whose card is not recorded `scripted = "none"` (the fallback card included); creatures, mounts and spirit summons do not count unless S3 records otherwise; unknown → held. A `named` NPC or a `merchant` at peace holds a line only until S3's observer has passed: from then on what the game says for them is a talk, and every talk is told; hostile or fighting, they count again (WHY§1801). Before S3, no persona own-initiative line, and generic lines are suppressed within 15 m of any persona or any non-persona `named`, `merchant`, `summon:npc` or `invader` NPC (every own-initiative line);
- the speaker is not speaking scripted dialogue: its kind's scripted-line detector is verified and reports it silent for ≥ 1 s, or S3 (or S7's camp recordings) recorded that its kind has no scripted combat lines (`scripted = "none"` in the card file, the persona's form row or `types.toml`'s per-boss entry; default `unknown`); unknown → held (every combat line). A record of silence is held against the game's own talk record while the game runs: a row that it names once is held again from then on, and the log says `not_silent` (WHY§1763). For the common fighters the game's data stands for S3's measure, with the owner's word (O250); for the great foes and the called ones it doesn't: they stay held until measured, and one whom the game never voices speaks no line at all (O217, O249);
- for a persona's line to the Tarnished (§8.9), the request and the display both need them within `range.talk_m`, and in view beyond 8 m; a line asked for there may still be shown up to 4 m beyond it;
- a greeting or any line addressed to the Tarnished needs the Tarnished not concealed from the speaker (crouching more
  than 5 m from it, or under an invisibility effect, each once verified in game; §6.5; ARCH §8.7): while it is, no
  greeting and no line addressed to it starts (a greeting waits until it is not), and a conversation the Tarnished
  opens is untouched;
- and the family gates of §9.10 and NPC §9.4.

**Pacing** (O31) is the only limit on how often NPCs speak, in three rules:
1. **Gap (time between lines).** At least `pacing.gap_s` between any two own-initiative lines, whoever speaks them, in any class; and at least `pacing.group_gap_s` between two Combat-class lines from one fighting group (a squad, NPC §9.3; the Tarnished's side counts as one group). `player_fell` is exempt from both gaps and from its window's cap, so neither a line just before nor a full window can block the death gloat (§1.4); it is still recorded in the window.
2. **Window (lines within a time window).** In any rolling `pacing.window_s`, at most `pacing.fight_max` Combat-class lines, `pacing.idle_max` Ambient-class lines and `pacing.talk_max` Autonomous-class lines. A live call's reservation counts as a line (below).
3. **Cooldown per event type.** Once a line of reaction type T is admitted for key k, no other line of T for the same key is admitted for `reactions.T.cooldown_s` of play time. The key is T's **scope** (NPC §9.1): `speaker`, `squad`, `speaker+other`, `speaker+status`, `speaker+subject`, `persona+stage`, `persona+item` or `global`. This is how one rule replaces "once per spawn", "first of the squad" and "once per item per journey".

Pacing defaults and bounds (`settings.toml` `[pacing]`, in play time; the Pacing page, NPC §10.6; cooldowns per type are in NPC §9.1):

| Key | Default | Bounds | Player label |
|---|---|---|---|
| `gap_s` | 2.5 | 0.5–10 | Time between lines |
| `group_gap_s` | 8.0 | 0–30 | Time between lines from one fighting group |
| `window_s` | 60 | fixed | No setting since 2026-12-23 (WHY§1674): a minute, so the limits below are "a minute" |
| `fight_max` | 6 | 0–20 | Lines per window in a fight |
| `idle_max` | 2 | 0–8 | Idle remarks per window: off 0, sparse 2 (O14's default), normal 4 |
| `talk_max` | 4 | 0–12 | Talk per window: greetings, quest business, exchanges, autonomy, witness remarks, calm status lines |

**The reservation rule for live calls.** A request that needs a model call (a persona line in the Autonomous class; a
generic autonomy tick; a next-speaker decision, which shares one reservation with the line it chooses, §9.7) is sent
only if admission (NPC §9.4, step 3) would admit a line at that moment. Sending it takes one window slot and holds the
cooldown key (a **reservation**), so no second call for the same key goes out while the call is in flight or its line
waits. When the line displays, its window entry takes the display time and the type's cooldown starts; the gap is
checked again at display. A reservation that ends with no line shown (silence, a failure, a timeout, an unshown
discard, or a cancellation: an input epoch, native talk or a scripted line within 20 m, a conversation opening, the
player's `Submit`) keeps its window slot until the slot ages out from the send time, and releases the cooldown key;
autonomy, whose cooldown is its period, records it at send. So model calls per window never exceed the class's cap,
and an NPC is prompted only when pacing would let a line through.

Opening any box advances the player-input epoch, which drops pending own-initiative lines (#691). Deadlines are stamped in the overlay's own clock, which drops a late bark at draw time (P2 §2.3, J3 #13).

### 9.5 Display

- The **bottom-left feed** comes first: ≤ 3 lines, 4 s each, and it needs no camera.
- **Floating labels** join in the same milestone once `camera` passes:
  - projected from the render feed;
  - opacity steps down between 5 and 30 m;
  - held for `clamp(1.0 s + 0.06 s × chars, 1.8 s, 3.5 s)`;
  - an edge chevron for off-screen speakers ≤ 12 m; beyond that, the bark is dropped;
  - no speaker name on on-screen labels (ER03 §3.2).
- A persona's line to the Tarnished uses the lower third (§8.9); other own-initiative lines use labels and the feed, a persona's with its name in the feed.
- A conversation page outranks every bark.

### 9.6 When the player addresses a generic NPC

The talk key on a card with `replies` opens a one-line **call-out** box: "Call out to Godrick Soldier", 80 characters, with a red edge reading "the world does not wait". A non-hostile character converses instead (§7.8, O45).

**Gate:** the target's `dialogue` allowance holds (§7.6); no boss fight; not in combat; no engaged (≥ 0.6) hostile ≤ 25 m; **no hostile ≤ 10 m, the target included** (J1 #18). An unaware sentry at range is fair game.

Send makes one `bark_live` call (1.5 s to first token, 3 s total, ≤ 12 words). On a miss, an `addressed` seed is used. The reply appears as the target's label. Each call is one exchange, and the player may call again (O31): nothing is remembered and nothing changes in the game, and the soldier attacks when its AI decides to. Danger closes the box. Ships in v0.6 (J2 §5).

*As built (2026-12-22; NPC §9.7, WHY§1528):* the box closes as the line goes, the target is found by the camera, and
`features.callout` turns it off.

### 9.7 Greetings and NPC-to-NPC exchanges

NPCs may greet the Tarnished or each other to start a dialogue, and react to each other's lines, limited only by pacing and allowances (O34, O39).

- **`greet_player`.** On `CameNear{X, Tarnished}`: X not hostile to the Tarnished, with a voice source and the allowance. Personas speak one live line (§8.9), and so, since O45, does a non-hostile NPC bound by a character profile, once S8 allows its calm lines, its `greet_player` seeds the fallback (O44; §7.7, §7.8). Generics greet only from a card that is not hostile, from its pool alone, because seed rule 8 ("no friendly greetings toward the Tarnished", NPC §4.4) stays for cards; the six v1 cards and the fallback are hostile, so in v1 only personas and non-hostile NPCs bound by a character profile greet the Tarnished.
- **`greet_npc`.** On `CameNear{X, Y}` for two NPCs on the same side (the same card or the same live team), or, once S7 verifies the team-pair table, a pair it marks not hostile, with the Tarnished within `range.hear_m` of X, so the player overhears it; cooldown 300 s per pair. It opens an exchange (below).
  *2026-12-19, as built for personas (WHY§1381):* X is the one nearer the Tarnished, and Y greets X where X may not
  speak; a pair first seen together never greets. Personas greet with a live line and no seed; cards will greet from
  their pools (roadmap S13.2.c), as no card shares a side with a persona before S7's team-pair table.
- **One line, several motives.** A persona's greeting carries a news cue when one is armed (O30) and the quest business when `stage_talk` is armed (its task block then renders the `stage_talk` motive line alone, which already says the Tarnished is near, never both lines; NPC §7.8); one line serves all of them, and each motive's cooldown is recorded.
- **Priority inside `Autonomous`** (0 is highest): `stage_talk` 1, `greet_player` 2, `answer` and calm status lines 3, `saw_kill` and `saw_victory` 4, `greet_npc` 5, `autonomy` 7.
- **The next speaker at a shared place** (ARCH §11.8; WHY§98, WHY§99). Where several profiled NPCs could speak up at
  once (a hub such as the Roundtable Hold), the next own-initiative speaker is a decision call on the `decisions` slot
  (§11.2): code builds the legal options, the NPCs that every gate and pacing would admit now, each with its `stirs`
  and the motive that armed it, and always offers silence; the model picks one; code takes the line's addressee from
  its motive's talk target, never from the model. The rules fallback is the priority order above. Answers keep their
  own rule ("Who may answer", below), and a place with one candidate needs no decision.
  *2026-11-21, O97, replacing "code takes the line's addressee from its motive's talk target, never from the model":*
  the decision picks the speaker and whom it addresses together, from pairs code builds (each legal speaker with each
  addressee the motive allows that is present and legal for it: another NPC, the Tarnished where a line addressed to it
  would pass its gates, or no one), silence always offered, at most 12 options (NPC §9.2). The motive's own speaker and
  talk target are the rules' pick and the fallback, and there is no call with one legal pair.
- **Lines are events.** Every shown own-initiative line and every committed reply is an `NpcSaid` event (§6.5): P with a profiled speaker (a persona or a character, O45; stored, with its audience), K with a card speaker (RAM only, TTL `heard_ttl_s` = 6 s, key `said:{speaker}`). It carries `to` (the addressee, if any), `motive` and the line (a card's text is held in RAM only, with its pool or seed id). The speech radius (16 m) decides who hears it.
- **Who may answer.** The addressee, if the line has one; otherwise the nearest listener within 16 m, on the speaker's side for a calm line and on either side for a Combat-class line, except that outside a fight, with two or more profiled listeners eligible, the next-speaker decision picks one of them or silence (above; NPC §9.8). Never the speaker itself (never react to your own lines). The answerer needs the `npc_to_npc` feature and allowance, a voice source, alive and conscious, and no conversation with the Tarnished. *2026-11-21, O97:* an answer is addressed to the heard line's speaker unless a decision's pair names another addressee (the Tarnished or another NPC that heard the line); a line with an addressee is still answered only by that addressee, so the rule below that ends a chain holds.
- **Persona listeners.** The heard line enters block 9's "just now" lines (MEM §1.4:
  "{speaker} just said to {to}: "…"", the quoted line cut at a word boundary, with "…", so that the whole heard line
  stays ≤ 25 tokens by MEM §0's estimate) only if the names leave room for 3 words or more; otherwise the persona gets
  "{speaker} just said something to {to}." without the text (a line with no addressee:
  "{speaker} just called out: "…"" / "{speaker} just called out."). A heard line never adds a `known()` path (as the
  Tarnished's word never does, MEM §12.5), so no news spreads between personas (§18, "Shared news"). Outside a fight,
  with `npc_to_npc` on, the persona may answer with one live line (Autonomous class, the `answer` motive line of NPC
  §7.8). In a fight, personas answer only through their combat types. A listener bound by a character profile follows
  the same rule since O45 (§7.8).
- **Generic listeners** answer from authored response pools keyed to the line they answer: pool key `{card}@{hash}/{variant}/answer:{answered_trigger}/{ctx}`, generated by `bark_pool` with the answered key's last 6 lines as the moment, plus 3 `answer` seeds per card that fit any line ("Aye." "Hm. If you say so." — ours). Combat class in a fight (cross-side banter is natural: a soldier answering Blaidd's taunt), Autonomous outside.
- **Exchanges.** A greeting between NPCs (`greet_npc`) or any heard line can open an exchange; its lines form one group for admission step 2 (NPC §9.4). The player sees it as overheard lines (labels and feed). Native talk and the player's own conversation take precedence (§9.4).
- **Setting:** `features.npc_to_npc` (default on) and the `npc_to_npc` allowance per type and slot (§7.6).

**How pacing stops a chatter loop.** Three soldiers A, B and C at a camp, the Tarnished 15 m away and unseen:

| t (s) | Line | Why |
|---|---|---|
| 0.0 | A greets B (`greet_npc`, addressed to B) | Pair (A, B) cooldown 300 s starts; talk window 1/4 |
| 2.5 | B answers A (`answer`) | The addressee answers; B's `answer` cooldown runs to 22.5; window 2/4 |
| 5.0 | A answers B (`answer`) | A's own `answer` cooldown was free; window 3/4 |
| 11.0 | — | A's line, addressed to B, expires (6 s TTL); only B may answer it, and B is cooling down: the exchange ends |

The rule that ends it: a heard line lives 6 s, shorter than the 20 s `answer` cooldown, and a line with an addressee (the Tarnished or an NPC) can be answered only by that addressee, so every participant answers at most once per 20 s and the chain dies when the next answerer is cooling down. The gap (2.5 s) and the talk window (4 per 60 s) bound the rate on top. No count and no chain depth exist.

### 9.8 Autonomy

An NPC within range can be prompted every period, a setting, to speak (O37). It may talk of whatever it likes; the task offers it one of the subjects its profile likes to talk about (2026-11-07, O30; §7.7).

- **Timer:** `AutonomyTick{subject}` for each NPC every `autonomy.period_s` (default **120 s**, bounds 30–1,800), phase-staggered by `hash(handle) mod period` (the `IdleNear` precedent, ARCH §8.2), emitted only for NPCs within `range.talk_m` (profiled NPCs) or `range.hear_m` (cards) of the Tarnished. The tick is emitted whatever `autonomy.enabled` says: that switch gates only the `autonomy` motive, so `stage_talk`, which also uses the tick as an edge (§8.9), still fires with autonomy off.
- **Eligible** when `autonomy.enabled` and the `autonomy` allowance hold, the NPC has a voice source, is alive and conscious (a card or character only once S8 verifies the sleep or senseless signal, O44), passes the calm gates (§9.4, NPC §9.4), is not in a fight (in a fight its combat motives speak) and is not already in an exchange; and **pacing would admit a line now** (admission step 3, Autonomous class, key `autonomy:{speaker}`). Otherwise the `autonomy` motive skips the tick and makes no call.
- **The call:** a persona or, since O45, a character on `dialogue` with its own prompt (a character's built from its bio, §7.8) and the autonomy task (NPC §7.8); a card on `bark_live` with its profile block (NPC §7.8). Each call offers one of the speaker's `subjects`, by a pure rotation: index `(hash64(key, profile_hash) + ⌊play ms ÷ period ms⌋) mod n`, so consecutive ticks offer consecutive subjects and a replay offers the same ones (NPC §4.6). The model may take it up or speak of something else; with no subjects the task says only that a moment passes. Silence is a legal answer; the reservation keeps its window slot (§9.4), so silence spends the slot.
- **Ships:** v0.3 for personas (Kalé), v0.4 for generics; `autonomy.enabled = true` by default, except on the wizard's free-model presets.

Worst-case model calls at the default settings:
- Only the `Autonomous` class makes own-initiative calls (persona and character lines on `dialogue`, card autonomy ticks on `bark_live`). `Combat` and `Ambient` lines, persona and character combat lines included, come from seeds and pools and call nothing at the moment they play.
- By the reservation rule, own-initiative calls are at most `talk_max` per `window_s`: 4 a minute, **240 an hour**, whatever the number of NPCs or the autonomy period. The timer alone would give N × 3,600 / period (32 NPCs at 120 s: 960 an hour).
- Cost at that worst case: all persona lines ≈ 240 × $0.0002 ≈ **$0.05 an hour** on the cloud-budget preset (≈ $0.10 with DeepSeek V4 Flash on `dialogue`); all generic ticks ≈ 240 × $0.00006 ≈ $0.014 an hour (≤ 615 tokens each, with a subject and `instructions`) (ER06 prices, LIKELY and volatile). Typical play is far lower: one persona in range for two minutes costs a greeting and at most one autonomy line.
- On a local provider: at most 4 short requests a minute. The priority becomes replies (`dialogue`) > own-initiative `dialogue` requests > `bark_live` > `memory` > `bark_pool`, and an own-initiative request is cancelled by the input epoch, so it never delays the player's reply.
- Not own-initiative, so outside this bound: conversation replies and call-out replies (player-driven), and pool generation (≤ `pools.max_jobs_per_session`, 60 jobs a session, persona and answer keys included).

### 9.9 Status reactions

NPCs know their own status effects, see each other's, and react in words: with no actions in v1, a warning, a plea for help and fear are spoken, and fleeing and healing come with actions later (O40, O41). Statuses are our own event types; every status is game knowledge, LIKELY, until S8 confirms it as a mechanic with its gauge slot and its SpEffect classification, and a status S8 does not verify never fires:

| Status | Event shape | Own words ("you, now") | Witnessed words ("just now") | Feeds `conscious` |
|---|---|---|---|---|
| `Frostbite` | Lasting: `StatusStarted` / `StatusEnded` | "frost biting you" | "{x} is frost-bitten." | No |
| `Poison` | Lasting | "poison in your blood" | "{x} is poisoned." | No |
| `ScarletRot` | Lasting | "rot in your flesh" | "{x} is rotting where they stand." | No |
| `Sleep` | Lasting | — (an asleep NPC never speaks) | "{x} has fallen asleep." | Yes: asleep |
| `Hemorrhage` | Burst: `StatusBurst` | "bleeding badly" | "{x} is bleeding badly." | No |
| `Madness` | Burst | "your mind reeling" | "{x} reels, as if struck mad." | Briefly: senseless while it lasts, if S8 shows a stagger |
| `DeathBlight` | Burst | — | "{x} has dropped dead where they stood." | The victim is dead |

- **Own and witnessed.** The subject perceives its own statuses (`direct`); others within the witnessing radius (20 m) perceive them (`witnessed`; for the Tarnished, also `on_screen`). There is no line-of-sight test in v1 (§5.4). The "you, now" line carries an NPC's own active statuses (§8.3, block 9); others' visible statuses reach a persona as "just now" lines (MEM §1.4) and a generic through the K store.
- **Reactions spoken in v1** (NPC §9.1): `status_self` (pain or fear at its own status), `status_plea` (asks its side for help or a remedy, in words only), `status_warn` (warns someone on its side of their status), `status_foe` (remarks on a foe's status, a taunt or a note of fear). Each is a Combat line in a fight and an Autonomous line outside one. Outside a fight a persona speaks one live line with the status motive (NPC §7.8), within `talk_max`. Pools are keyed per status (`status_self:poison` …); seeds are 3 status-neutral lines per card and per fighting persona for `status_self` and `status_warn`. Lines describe in words and promise nothing (the hard promise lint): "Someone, a remedy!" passes; "I'll heal you" does not.
- **Fail closed.** Until S8 passes, no status event is emitted, no status word reaches a prompt and no status line plays; the settings and allowances exist and do nothing. Each status goes live separately, as S8 verifies it.
- **Setting:** `features.status_awareness` (default on) and the `status_awareness` allowance per type and slot (§7.6). With the feature off, no status word reaches any prompt and no status line plays, as before S8; status events still feed `conscious`. With an NPC's allowance off, its prompts carry no status words, neither its own in "you, now" nor others' in "just now", and it speaks no status reaction (`status_*`); other NPCs' awareness is unaffected. With `self_awareness` off and `status_awareness` on, the "you, now" line renders the status words alone.
- **The link to "conscious".** S8's sleep signal (the sleep ailment's SpEffect, and resting or lying animation ids for scripted sleepers) is the runtime half of `conscious` (§8.9): it can lower `awake` to `asleep` for any NPC, persona or generic, and a sleeping NPC neither speaks nor, as a persona, perceives.

The GAL fields this needs are owed to S8, and none is verified (§16.1, the S8 row).

### 9.10 Combat for every combatant and boss fights

Combat dialogue is on by default for every type, for any NPC engaged in combat with the Tarnished or with each other, boss fights included, and a combat line fires only when its NPC is not speaking scripted dialogue (O42).

- **The `boss_fight` allowance** exists for every type and slot and is **on by default**; the player can turn it off per type. During `boss.active` only combat lines play; calm motives wait, because the Tarnished is in combat.
- **The scripted-line rule.** A line in a boss fight needs its speaker's kind and every bar holder's kind to pass the scripted-line gate (§9.4). "Speaking scripted dialogue" is read per NPC from S3's talk observer and the `NativeLineHeard` seam, which goes live as a detector of scripted combat and boss lines, not only talk menus, for each kind S3 verifies (per kind: ≥ 95% of ≥ 30 scripted lines of that kind detected as "speaking" within 0.3 s of their start, and no "speaking" report over 10 min of that kind's combat with no scripted line playing). For a bar holder with no persona, the kind is the boss itself (its NpcParam family), not the `boss` type: each boss is verified, or recorded `scripted = "none"`, on its own, in `types.toml`'s per-boss entries (data only, never a row on the page), and a boss S3 has not recorded stays held. Until S3 verifies a kind, that kind's lines in a boss fight are held: the default is on, and it takes effect kind by kind as the detector passes. Kinds that S3 or S7 recorded as having no scripted combat lines need no detector.
- **Display.** The existing presentation gates hold: no line over a banner; our lower third sits above the native subtitle band; if a scripted line starts while ours shows, ours fades over 300 ms, and a pending one waits within its expiry or is dropped.
- **Bosses' own voices.** A boss bar holder with no persona has a voice only when a character profile binds it (§7.7):
  ours, for every named boss, from v1.0, or the player's own (O43 as updated). It then speaks combat lines only, from
  its profile's seeds and pools, never live, once S3 has recorded that boss; without a bound profile it says nothing,
  whatever its allowance (O19 for shipped content). A named boss the game never shows calm keeps the seen fields and
  never converses, and one of a voiceless kind (§7.1 F) never speaks: our bio for it holds the seen fields only (§7.8).
  Personas in their boss or hostile forms (Patches in his cave, Blaidd at `mad`, Alexander at the end of his road, Varré
  at `maze_fight`) speak combat lines in their own voice once S3 has verified their scripted-line detector.
- **Engagement between any two combatants** (§5.3, ARCH §8.7): the machine runs per pair (A, B) on hostile sides: the
  Tarnished and a hostile NPC (as today, with every start condition), or two NPCs on different sides that exchange hits
  or that the team-pair table marks hostile. For NPC pairs only two start conditions exist: `Hit` (0.9), a hit exchange
  between them (`Struck{att: A, vic: B}` either way, from HP deltas and `last_hit_by`, both read today), from v0.4 once
  S7 has verified `last_hit_by` for NPC attackers (until then NPC pairs never engage, `FoeKilled` is not emitted, and a
  `Struck` on an NPC victim whose `last_hit_by` names another NPC carries no `att`); and `Near` (0.6, ≤ 8 m), only once
  S7's additions have verified a **team-pair table** in `teams.toml` (which live team pairs fight each other). Lock-on
  conditions are the Tarnished's only. An NPC's current AI target has no tested offset (ER05 §6.2); S7 may find one
  later behind the same signal. Squads form per side (same card, or the same live team for non-card NPCs).
- **Named NPCs in combat** speak combat lines in their own voice, **from seeds and pools, never live**: a combat line
  is worth showing only within its 1.2–3 s expiry and C6 wants 95% within 0.5 s, which a live call (1.5 s to the first
  token on `bark_live`) cannot meet. Seeds: `[seed]` in the persona file, 3 lines for each combat type the persona can
  meet (`engaged`, `struck_hard`, `low_hp`, `ally_fell`, `foe_fell`, `status_self`, `status_warn`, `answer`: 24 lines)
  for the four personas who fight in v1 (Blaidd, Alexander, Patches, Varré; Kalé and Boc never fight); a summoned NPC
  speaks from its bio's companion layer, `companion.skills`, `companion.beside` and its combat seeds (§7.8). Pools:
  `bark_pool` jobs with the shared bark frame (cache A) and the persona block (cache B: identity, voice and the active
  stage's `road`, and for a summoned NPC its companion layer), whose attitude comes from that identity and road, with
  no hostility or amnesia clause; validated like card pools, and grounded like every background job (§10.4); key
  `persona:{id}@{persona_hash}/{stage}/{trigger}/{ctx}`, `ctx` the opponent bucket (NPC §9.5). The latency budget is
  the persona combat line row of §1.4: shown ≤ 0.3 s after the event, dropped at expiry. They show as labels and feed
  lines, with the persona's name in the feed.
- **Audience:** combat lines are `NpcSaid` events heard within 16 m, so the other side may answer (§9.7).

Pacing in a busy fight (default settings; S3 has verified Blaidd's scripted-line detector, and S7 has verified `last_hit_by` for NPC attackers and recorded `scripted = "none"` for the Godrick soldier and Vulgar Militia cards; the Tarnished and Blaidd, a persona ally, against a squad of three Godrick soldiers S1–S3 and a pair of militia M1–M2; ✓ admitted, ✗ refused, with the rule that refused it):

| t (s) | Event | Request | Result |
|---|---|---|---|
| 0.0 | S1 engages the Tarnished (hit, 0.9); S2 and S3 within 8 m (0.6) | `engaged` from S1, S2, S3 | Admission step 2 keeps S1. ✓ line 1. Squad S's `engaged` cooldown runs to 20.0, its group gap to 8.0 |
| 0.5 | M1 engages Blaidd (hit) | `engaged` M1; `engaged` Blaidd | Gap (2.5 s) not met; M1 waits as the class's pending request and lands at 2.5: ✓ line 2. Blaidd's request expires at 3.0 ✗ |
| 3.0 | The Tarnished lands a heavy blow on S2 | `struck_hard` S2 | Gap met at 5.0, but squad S's group gap runs to 8.0 and the request expires at 5.0 ✗ |
| 6.0 | M2 lands a heavy blow on Blaidd | `struck_hard` Blaidd (seeded, his own voice) | ✓ line 3 (the Tarnished's side has not spoken) |
| 9.0 | The Tarnished kills S1 | `ally_fell` S2; `foe_fell` Blaidd | S2: ✓ line 4 (group gap met at 8.0). Blaidd: gap to 11.5, his side's group gap to 14.0, expiry 12.0 ✗ |
| 14.0 | M1 falls below 25% HP | `low_hp` M1 | ✓ line 5 (militia group last spoke at 2.5) |
| 21.0 | S3 engages again after a pause | `engaged` S3 | Squad S's `engaged` cooldown is over (20.0) and the group gap is met: ✓ line 6 |
| 30.0 | The Tarnished kills M1 | `ally_fell` M2 | `fight_max` (6 in the window since 0.0) ✗; the window frees a slot at 60.0 |

Six lines in the first minute, never closer than 2.5 s, never more than two labels on screen (each holds 1.8–3.5 s), no squad speaking twice within 8 s, both sides heard. With the defaults the camp of five (`camp_of_five.scn`, NPC §9.6) gives three lines: `engaged` at the first hit, then `ally_fell` at the first and third kills (the second and fourth fall inside the squad's 20 s `ally_fell` cooldown).

---

## 10. Memory and knowledge

### 10.1 The model, and why

Four stores (MEM §2.1):
- an **append-only event log** with audience rows (`how`);
- deterministic **facts**;
- **claims** (keepsakes with `basis = said`, promotable through `check_key`);
- a versioned per-NPC **journal** (every profiled NPC, O45): a first-person summary of ≤ 120 words plus ≤ 8 keepsakes
  of ≤ 25 words, each one witness's own memory, with `basis`, `weight` and `about`, an `emotion` and up to 2 `tags`
  that the model picks from closed lists, and a `type`, `actors` and `place` that code sets from the events it cites
  (MEM §2.3).

Beside them, a per-NPC **lived layer** for each journey (every profiled NPC that converses, O46; §7.8): its feeling and
trust, what it has learned and aims that changed, updated at quiet moments from the memories it cites (MEM §13.2). It
is built from the journal and versioned beside it, not a fifth source of memory (MEM §2.1, §13).

The journal is sent **whole**: no retrieval, no ranking and no embeddings in v1. Why:
- about 140 profiled NPCs in the base game (§7.8), most met briefly at fixed places (ER06 §5.4); whether the roster
  needs retrieval is designed with our own engine (§7.8);
- keepsakes keep the callbacks that summaries fade;
- one strict-JSON job per conversation suits small models;
- the log keeps the raw material, so scene memories can be backfilled later behind `Recall` (J2 G9, J3 #23).

When recall comes, after v1 (MEM §4.5's `SceneRecall`), code gathers the candidates (the actors present or named; two
searches, on the player's line and on the conversation), diary entries stay out of it, and a gate on the `decisions`
slot picks the memory meant or none, its question naming the setup, the matter and the outcome (MEM §4.5; ARCH §11.8).
Code gathers and the model picks: no model is handed an index or told the joins (WHY§99).

This replaces P1's FTS notes and their tuned weights (J2 #9).

### 10.2 What profiled NPCs remember

| Kind | Content | Written by, when |
|---|---|---|
| Event history | Lines said to or near them; deaths, attacks and rests witnessed; `FoughtBeside` | Augur, at emission |
| Facts | `met_count`, `seen_count`, first and last place and playtime met, `times_attacked`, `fought_beside`, `seen_player_die`, `stage_seen`, `world_seen` (what the persona knew of the land at its meetings; MEM §12.7) and `world_seen_pt` (when that was last recorded; MEM §12.13), `world_cued` (each item a reaction cue has offered it in this journey, with the pt of its last cue, for the `news` cooldown; MEM §12.13), `spoke_pt` (the cooldown keys of its own unprompted lines, folded from its `NpcSaid` events; MEM §2.2), `told_name`, `verified:<key>` | Core, deterministic, immediately |
| Disposition | −2..+2, shown in words, ±1 at most per conversation (P1 §7.2) | Memory job, bounded by code |
| Journal | Summary plus keepsakes. The heaviest keepsake about the Tarnished with weight ≥ 0.7 is **protected** from eviction (P1 §7.4) | Memory job, at conversation end; each profiled witness of a scene in its own job (§10.3) |
| Lived layer | Its feeling and trust towards the Tarnished and others, what it has learned, aims that changed; per journey, never in a shipped file (§7.8) | The lived layer's update, at quiet moments, changing only what cited memories justify (MEM §13.2, §13.5) |

Cards remember nothing. Their per-handle cooldowns live in RAM and clear on rest, death or loading. Since O45 every NPC with a profile, personas and characters alike, remembers as this table says, keyed by its profile id, and a keepsake may be about another NPC it dealt with (§7.8).

### 10.3 The memory job

- **Runs** when calm: on cloud after 10 s without combat; on local at the next rest or after 45 s calm.
- **One memory per witness:** each profiled NPC in a scene's audience writes its own first-person memory of it, in its
  own job, as schema-bound data (place, emotion, importance, tags, type) with actor ids, deduplicated by event id, so
  no scene is remembered twice by one NPC (MEM §2.3). Besides the NPC spoken with, a job is created for one that
  overheard ≥ 2 of the conversation's player lines, or saw an attack, a death or a boss victory; a job created by a
  witness alone is at most one per NPC per 10 minutes of play (provisional; MEM §3.1).
- **Input:** persona brief, current journal, committed lines, the "just now", knowledge and "As things stand now" lines
  that its prompts showed, pending notes from events (no extra call), and the stage gist and `road` with the news new
  to the persona since its last meeting (MEM §12.7). These are the grounded inputs of its dialogue and nothing more:
  only the layers of its bio unlocked for the journey, never a later truth (O86; MEM §3.3).
- **Output** (JSON schema where supported, else a strict parse): `{summary, keep[ids], keepsakes[{id|null, text,
  basis: said|seen, weight, about, emotion, tags[], refs[], check_key|null}], told_name|null, disposition_delta:
  -1|0|1}`. `keep` lists unchanged keepsakes by id, so they cost an id rather than a copy and the reply fits the slot's
  500 `max_tokens`. `refs` cite numbered evidence lines, which is how code checks `seen`, and code sets each keepsake's
  `type`, `actors` and `place` from them. At most 3 new keepsakes per job (MEM §3.4–§3.5).
- **Code validation:**
  - caps;
  - `told_name` only if a committed `PlayerSaid` contains it, marked heard when the NPC only overheard it (MEM §2.2);
  - `seen` only with a matching audience event, otherwise downgraded to `said`;
  - `check_key` only from a closed list (`slew:<boss>`, `name`, `great_runes>=n`), and promoted when its predicate holds; `slew:<boss>` also needs the persona to know that boss's world stage, so a claim it could not check stays a claim (MEM §2.5, §12.7).
- **World news is not journalled:** a keepsake about the world that cites only world-news lines (As things stand now, the since-line, a reaction cue or a world topic offer) is dropped, because the world model already holds it (MEM §12.7).
- **Failure:** 2 retries; then the job is deferred to the next calm window and the watermark stays put; after 6 attempts in all it is parked until a new conversation merges into it (MEM §3.2). Open conversations are closed and queued at playthrough start (ER06 §2.4).

### 10.4 Knowledge base, flag catalogue and spoilers

- **Catalogue** (`flags/catalog.toml`): `alias → {id | block + offset, kind (outcome | state), ng (reset | keep | unknown), src[], verified, spoiler 0..3, note}`. Everything else uses aliases. FromSoftware's developer flag labels are FromSoftware text, so they are **never stored in the repo**: the catalogue keeps only our own English `note` and a `src` pointer to where the label can be looked up (ER04 §7, MEM §6.1). Aliases and notes never reach a prompt.
- **Knowledge, in two layers** (proposal 0006; O171 to O180; MEM §5). A global library in our own words, `knowledge/lore/<category>/<subcategory>.toml`, holds the world's lore once: entries, their parts, and a part's versions, of which the last in file order that holds is given. Each NPC has a file of its own, `knowledge/npcs/<id>.toml`: segments of its own text and links to library entries, each with a certainty (`fact | rumour | belief`), and routed by `block` to block 7 (`known`, `always` or by topic), block 3 (`self`: its later truths) or `known(P)` (`news`: its ties and own stakes, §10.6). Every level has `when`, a list of criteria of which any one opens it, and a linked unit opens only when every level of its chain holds. Per turn: ≤ 4 `always` + ≤ 3 by topic, by keyword match on the last 3 player lines and the NPC's last line; the NPC's own text goes before the library's at an equal score. A persona file no longer says what an NPC knows (`[knowledge]`, `[[awareness.tie]]`, a stage's `knows` and `unlock` are refused at load). World stages are not knowledge units and take no `always` slot (§10.6).
- **Predicates:** `flag()`, `stage()` (a persona or a non-persona track), `boss()`, `world()` (a world stage holds), `knows()` (the NPC knows a world stage; an NPC's own knowledge file only, and `world()` in the library reads as it), `runes >= n`, `region()`, `journey >= n`, with `&&`, `||`, `!`; in an NPC's own knowledge file also `during()` and `since()` (its own stage track) and, in its `known` and `self` segments, four memory terms, `met`, `attacked`, `beside` and `saw_fall` `>= n` (proposal 0008; O188 to O190), which read what the engine recorded by rule, are read once when a conversation opens, and only narrow: no spoiler rule leans on one (MEM §6.5).
- **Spoilers by grounding alone** (O86, simplifying O36). The playthrough state is the one mechanism: each prompt says
  what the NPC knows at its stage, what it is doing and its own part in its quest (for example, what it asks of the
  Tarnished at that stage), and the memory job, the lived layer's update, the pool jobs and any later diary or summary
  job read the same grounded inputs, never more (MEM §7). What a prompt holds is safe by construction, so there is no
  forbid list in a prompt (O36), no locked-term set, no output lock on model text, no tell or reveal list and no
  fallback ladder. Its layers (P3 §7.6, as O86 leaves them):
  1. structure: the public/private split, the bio's first-meeting and revealed layers (§7.8), stages, and the
     criteria of the knowledge files;
  2. positive grounding: block 5b and world-frame items 4 and 9 set out the present (§10.6); `forbid` stays as
     eval-only data, the topics of each character's test questions;
  3. runtime names: a character's own name stays out of its own prompt fields until the game has shown it (§7.2);
  4. the developer-label firewall.
- **Unlocks by a read flag only:** `spoiler ≥ 2` content unlocks only when every flag in its predicate has an id from
  research, confirmed in play or not (O209, which withdrew the verified-only half of P2 §7.4); one with no id yet can
  hide content but never unlock it. In the knowledge files each criterion of a
  list passes this on its own (O173), at the unit's effective spoiler, the highest along its chain. A unit of spoiler
  1 or more is never open at every state (KN5). v1 ships strict mode only.
- **Review, not lint:** authored stage texts, roads, knowledge texts and bio fields are reviewed when they are
  written, the public fields by the Stranger Test (§7.8). A release refuses a library entry or an NPC's knowledge
  file whose review is still to come (KN10), and the unlock golden shows a reviewer the units open for each NPC at
  each fixture state (proposal 0006 §9.4).
- **The model's own knowledge** is what remains. A few test questions per character check what the model already knows
  of Elden Ring from its training (C9; NPC §12.1); a model that leaks is replaced, or a later decision switches on a
  light check. *Since 2026-12-20 (O223):* the larger model's class passes C9 and two smaller models do not; the light
  check is being planned as the remedy for smaller models, and comes back to the owner before it is built.
  *Since 2026-12-20 (O224):* it is built as planned: a few keys a character, shipped as fingerprints, each firing when
  a reply holds it and that turn's own prompt holds no form of it, checked at the step that checks every sentence
  before it is shown, spoken or kept, with one switch beside the model's slot whose default waits for the fair test.
  *Since 2026-12-20 (WHY§1433):* the switch is `features.light_check`, on until the owner settles its default after
  the fair test; conversation replies are checked (S7.13.d part (b)), barks, pool lines and what is stored next, and
  its control on the pages comes with the Requests row.

### 10.5 Persistence, rollback and NG+

- **File:** `%APPDATA%\EldenNet\saves\<SteamID64>\pt-s<slot>-<fp8>.sqlite`.
  - The SteamID comes from the save folder name (ER01 §11). If there are several, the folder holding the most recently modified full-size save file of any name (so ERSC's `.co2` and a player's me3 `savefile` name count), preferring one written since the game started (MEM §8.2).
  - `fp8` is the first 8 hex digits of `blake3(steamid ‖ slot ‖ name ‖ archetype ‖ starting gift if readable)` (the
    starting gift is the game's creation-time keepsake item, not a journal keepsake; MEM §8.3). Body type is excluded
    because it can change.
  - A new fingerprint in a used slot archives the old file.
- **Global files:** `pools.sqlite` and `diag.sqlite` (traces, rotated at 50 MB).
- **Hygiene:** WAL, `synchronous = NORMAL`, 64-bit keys read as 64-bit, locale-proof number formatting, a numbered
  migration runner (one transaction each, its statements split by SQLite's own statement parsing), tests with
  realistic ids, and a backup at each playthrough start, keeping 3 (MEM §8, §10; WHY§98).
- **Rollback clock** = `play_time` (SN04 §13.4):
  - DB ahead by ≤ 5 min: a silent trim (events, journal versions, facts recomputed);
  - further ahead: a modal, *Forget* (default) / *Keep* / *New character*, with writes buffered until the player answers;
  - the trim path has an automated test (#825).
- **NG+:** journey = `ng_lvl + 1`. Earlier journeys, their lived layers included, are read-only and never injected.
- **Player control:** "Forget this NPC" and "Forget this journey".

### 10.6 Quest and world awareness

Owner requirement (2026-11-06): important NPCs know where their own quest stands, the quests related to it, and the stage the world is in, such as the star having fallen since Radahn's death. Two layers keep this exact and spoiler-safe (MEM §12):

- **What holds** is derived from the verified flag frame on every flag generation, in the pure core (`knowledge::world`). It has two parts:
  - **world stages** (`world/stages.toml`): 9 states of the land in v1, from the fall of the castle's lord to the capital buried in ash. They use outcome flags only, so the save itself is the latch and nothing is stored beside the flags;
  - **quest tracks:** each persona's `[[stages]]` list is its track, and `world/tracks.toml` adds tracks owned by no persona (Tanith's in v1). A track's active step is the last whose `when` holds, as for personas.
- **Who knows** is a pure rule, `known(P)`, over the persona's active stage, the `news` segments of its knowledge file (its ties and own stakes) and the `world_seen` fact. Six paths set the certainty: the persona's own stake, what the persona held at an earlier meeting, an authored tie, the sky where the persona's ground has one (what the whole land saw), its own ground (`home` and the stage's `at`), and word of the road (spoiler ≤ 1 only). News is known at the next flag frame. No path means silence, never "not yet".
- **Prompt:** block 5b "As things stand now", last in cache B (≤ 200 tokens): the stage's `road`, then at most 4 lines in two parts, the affairs tied to the persona's own and the land, each grouped by certainty (O36). Block 7 opens with one line of what is new since the last meeting, then at most one reaction cue line (below). Known news that does not fit competes as a topic entry.
- **Reactions (O28; which ones: O30, decided 2026-11-07):** a persona raises news unasked only when a recorded reaction cues it, in a reply or in its own greeting (O39), once the persona and the Tarnished have met before in this journey. The conversation subscriber computes the cue at each framed turn from what Augur, the flags, the world view and the journal have recorded; Augur's rules never read world state (W1). A code-only persona field, `awareness.news` (`close`, `plain` by default, or `eager`), chooses which reactions count:
  - **own stake**, for every persona: news new since the last meeting that touches the persona's own affairs;
  - **the Tarnished's part**, for `plain` and `eager`: a proved `slew:<boss>` claim for the item's boss;
  - **local talk**, for `eager`: news new since the last conversation that recorded what the persona knew, from its own ground, with that conversation at most 6 h of play ago (a native talk does not restart the 6 h).

  The cue is one fixed line in block 7 ("On your mind: …", ≤ 35 tokens), at most one per reply, offered until a reply carrying it displays; the model may still let it be. Its repetition follows the `news` cooldown (60 s of play per persona and item by default, O30, O31). Without a cue, world-frame item 9 lets the talk turn to the news (MEM §12.13).
- **Memory:** the journal never copies the world model; facts gain `world_seen`, `world_seen_pt` and `world_cued` (each item's last cue pt); a `slew:<boss>` claim is proved only when the persona knows that boss's fall.
- **Spoilers:** everything in §10.4 applies. Spoiler ≥ 2 news never spreads as loose word, and news a persona has not
  heard is never in its prompt. Every flag behind a world stage or track is a research lead until S6 verifies it
  (§16.1, MEM §12.12); in strict mode an unverified one keeps its item silent.
- **Content:** 9 world stages (three late ones, the capital's king, the lord of blood and the ashen capital, reach none of the stages authored so far; Boc's Altus and Leyndell stages, due before v0.5, will bring the first and the third to him; MEM §12.4), one non-persona track (up to three if S6 finds the festival's and Ranni's flags), a `road` for every authored stage of the six personas (Alexander's beats after the festival and Boc's after +7, his reveal stage `later_form` among them, are in no label and get stages and roads once S6 finds their offsets, before v0.5: MEM §12.12 item 9; until then the persona keeps an earlier road), ≤ 6 ties each, and a bridging stage wherever a road waits on a world event (NPC §3.6). Related quests in v1: Patches with Tanith (a track tie, once S6 settles which label set her block uses and records where Patches' +11 takes place); Varré with the lord of blood and Boc with the queen once S6 records them; Blaidd with Ranni and Alexander with the festival's host wait for their flags, or for the festival's own flags 9410–9413 (MEM §12.4, §12.12; NPC §3.6).
- **Profiled NPCs without a stage track** (O45): `known(C)` applies the same rule with no stage, so the sky, their `awareness.home` and where they stand now, word of the road and what they held at an earlier meeting set what they know of the land; their own story's stage enters only once a stage track exists for them (§7.8; MEM §12.5).

No new table or thread; speaking up adds `StageChanged` (MEM §12.14). Generic NPCs are unaffected in v1.

---

## 11. LLM layer and configuration

Waiting in part for our own engine's design (O84): see §7.8's deferred list. One principle runs through this layer:
**code gathers, the model picks**. Every model call gets only the records it needs, gathered by code by id;
bookkeeping stays in code; thinking is a last resort (WHY§99).

### 11.1 Client

- One OpenAI-compatible `/v1/chat/completions` SSE client plus `/v1/models` (ER06 §5.2), built in `en-llm`: our own
  SSE parser over libcurl (Linux and test builds) and the system's WinHTTP (Windows, loaded by its full path from the
  system directory). Providers are data: `{base_url, key_ref, headers, extra_body}`, with a quantisation floor where
  the provider offers one. *2026-11-21, O96:* and an `api_style`, `chat` (the default) or `system_one`, which only the
  `decisions` job reads: a decision call to a `system_one` provider goes as System One's typed question, through our own
  client written from the published protocol (O84; WHY§280), and every other request stays on chat completions (ARCH
  §11.1, §11.8).
- Reasoning is switched off per provider, and `<think>` is stripped anyway. A rejected request (HTTP 400, 404 or 422)
  is retried without the optional fields but never without the reasoning switch; a model that refuses reasoning off is
  retried once at minimal effort, and that is recorded about the model (ARCH §11; WHY§98).
- **Error classes:** first-token and total timeouts, rate limit, auth, bad request, server, empty, truncated, refused.
- **Health:** 3 failures → 60 s cooldown → the fallback model. 401/403 disables the provider.
- **Backup request:** when a cloud reply's first token is late (about 2.5 s, EST), the fallback model starts beside
  it; whichever streams first is kept, and the other is cancelled (ARCH §11).
- **Budgets:** a budget of requests per hour beside the per-slot budgets, and a bound on how stale a cached template
  value may be (ARCH §11; WHY§99).
- **Local GPU priority:** replies (`dialogue`, each with the addressee decision before it, O97) > own-initiative
  `dialogue` requests, each with the decision that chose it > `bark_live` > `memory` > `bark_pool`; an own-initiative request is cancelled by the input epoch, so it never
  delays a reply (§8.9, O37). Background jobs pause in combat.
- **Warm-up on approach** for Ollama (P1 §8.1).

### 11.2 Job slots

| Slot | Use | max_tokens | temp | First token | Total | Retries | On failure |
|---|---|---|---|---|---|---|---|
| `dialogue` | Persona replies; persona own-initiative lines (cancelled by the input epoch, §8.9) | 140 | 0.8 | 6 s (10 s local) | 20 s | 0, plus 1 lint regeneration (replies only) | Replies: fallback model once, then "…" and a toast. Own-initiative lines: the seed or silence (§8.9) |
| `bark_live` | Call-out replies; generic autonomy ticks (§9.8) | 32 | 0.9 | 1.5 s | 3 s | 0 | Seed |
| `bark_pool` | Pool batches | 600 | 1.0 | 15 s | 60 s | 1 | Keep seeds |
| `bark_fight` | One line of one fighter, as it happens (O262); on Combat's provider | 40 | 1.0 | 1.5 s | 3 s | 0 | Seed |
| `memory` | Journal job; the lived layer's update (MEM §13.8) | 1,200 (500 before O283) | 0.3 | 20 s | 120 s | 2, then requeue | Keep the journal, or the lived version |
| `selftest` | Wizard | 32 | 0 | 10 s | 20 s | 0 | Show the error |
| `draft` | The profile helper: one draft per click (§7.7) | 500 | 0.7 | 20 s | 60 s | 0 | Show the error; nothing is written |
| `decisions` | Decision calls (ARCH §11.8): in v1 the next speaker at a shared place and whom it addresses, silence always offered (§9.7), and whom the player's line addresses when two or more may answer (§8.1; O97); later the recall gate (§10.1); at most 12 options, the top 5 logprobs where offered | 100 | 0 | 1.5 s (3 s local) | 5 s | 0 (a System One call: one chat-format retry, O96) | The rules fallback, after a System One call's chat retry on the fallback model (O96) |

Unknown slot names fall through to `dialogue`; a preset that names no `draft` model uses its `dialogue` model, and one
that names no `decisions` model uses its `bark_live` model. Two more slots are reserved (O88): `actions` (NPC actions,
after v1) and `vision` (letting an NPC see the screen; designed in proposal 0011, O214, built within alpha). The files accept them, so that they keep their
shape, but no request uses them until their features exist; until then a request naming one falls through to
`dialogue` (ARCH §11.4). Every slot names its own provider, model and fallback, and a preset may name several providers
(ARCH §11.1, §11.4).
The `decisions` slot replaces the reserved `meta` slot and `DecisionRequest`. A decision call is our own format over
chat completions: code builds the legal options and the model picks one, through an enum schema where the provider
supports one and otherwise a plain answer read by meaning; questions are plain yes or no where they can be;
probabilities come from logprobs where offered, never with a hard confidence cut-off; thinking is off by default; and
a rules fallback always stands behind it (ARCH §11.8). Budgets are the same in every preset (SN00 §3 #4).
*2026-11-21, O96:* on a provider whose `api_style` is `system_one` (§11.1), a decision call goes as System One's typed
question instead, answered by a classifier with an option and its probabilities (such as TypeSafe's Jev, offered
through OpenRouter; WHY§280); on a failed, refused or late call it goes once as a chat-format decision to the slot's
fallback model, and then the rules pick, as for every decision. Chat stays the default and the fallback, since one
provider calls Jev experimental; a preset may name a System One model for `decisions` once it is measured (ARCH
§11.4). *2026-11-21, O97:* every decision keeps the same rules: code builds the options under neutral labels, the
model only picks one, at most 12 options, no call with one option, and the rules stand behind every call.

### 11.3 Recommended defaults (`models.toml`, volatile; ER06 §6)

| Preset | dialogue / bark_live | bark_pool | memory |
|---|---|---|---|
| **Cloud budget** (OpenRouter, the player's own key; the default, offered first, O88) | `google/gemma-4-26b-a4b-it` (fallback `gemma-4-31b-it`) | `deepseek/deepseek-v4-flash` | `qwen/qwen3-235b-a22b-2507` |
| **Cloud, NanoGPT** (the player's own key, O88) | To be measured (roadmap S8.1.h): `decisions` and `bark_live` need a first token within 1.5 s (ARCH §11.4) | To be measured | To be measured |
| Local 12 GB | Gemma 4 E4B or Qwen3.5-4B, Q4 | same, at rest | same, at rest |
| Local 16 GB+ | Qwen3.5-9B Q4 | same | same |
| 8 GB GPU | Cloud recommended | | |

Local probing: LM Studio :1234, Ollama :11434, llama.cpp :9931 (legacy :8080), KoboldCpp :5001, each confirmed through `/v1/models`. The wizard warns against `:free` models for pools and autonomy, and its free presets write `autonomy.enabled = false` (O37). X1 confirms or replaces the defaults.

*Since 2026-12-22 (engine 4dad5338, WHY§1567; decided, O229):* the first row is written, in `content/eldenring/models.toml`, and built
into the DLL: the 31B for conversation, `bark_pool` and `memory`, with the 26B as its fallback, and the 26B for
`bark_live`. NanoGPT's row waits for its measurement.

### 11.4 Config files and hot reload

*Since 2026-12-25 (O269, proposal [0019](../proposals/0019-one-place-in-the-games-folder.md)), from the next package on:*
`<install>` is `Game\EldenNet`, and the launcher stands beside the game as `Game\EldenNet.exe`. The player's own files
stay in `%APPDATA%\EldenNet`, as below (the owner, the same evening).

| Path | Contents |
|---|---|
| `<install>/` | `<game>\Game\EldenNet\` since O269, with the launcher beside the game's own program as `<game>\Game\EldenNet.exe`. `eldennet.dll`, `eldennet-dashboard.exe` (O232), `eldennet-devkit.exe`; `gal/` (builds, patterns, layouts, read at boot only). The shipped content is built into the DLL, `models.toml` with it since 2026-12-22; a `content/eldenring/models.toml` beside the DLL takes the built-in one's place (WHY§1567) |
| `%APPDATA%\EldenNet\config\` | `settings.toml`, `providers.toml`, `secrets.toml` (keys, never logged or bundled) |
| `<install>/plugins/` | From 1.1 (O66, O67): content plugins, each a folder with its `plugin.toml`, in the player's order (kept in `config\plugins.toml`), loaded after the shipped content and before the overrides; and, after v1.0, code plugins (O68). [Proposal 0001](../proposals/0001-plugins.md) §5 to §7 |
| `%APPDATA%\EldenNet\overrides\` | Same paths as `content/`: whole-file replacement, plus `disable.toml` (P3 §8.4) |
| `<game>\Game\GraceUI\` | GraceUI's own folder (`graceui.dll`, `graceui.toml`, `web\`, `fonts\` and its licence and notice files, GraceUI D51; GraceUI's own settings in `user\`, D84). EldenNet's DLL only reads it. Since O269 it comes in EldenNet's own download, unpacked beside `EldenNet\` |
| `%APPDATA%\EldenNet\profiles\` | The player's own profiles: `layers\` over shipped profiles, `characters\` of their own and an optional bio of the Tarnished (§7.7); never shipped, bundled or uploaded |

`settings.toml` (schema 2) also holds pacing, ranges, autonomy, reactions and allowances (ARCH §11.5). A watcher
(`ReadDirectoryChangesW`) with a 500 ms debounce parses (toml++, unknown fields refused), validates and swaps
atomically. On error the old version stays and a toast names the file and line. Caps: 64 KB per file (the flag
catalogue 256 KB, WHY§1685), 24 KB per persona (WHY§1713), 16 KB per card or character profile, 8 KB per player profile
file; 4 MB per content plugin (EST).

### 11.5 First run and self-test

The wizard opens at the title screen, where the gate's title clause permits its network calls (§3.4):
1. notices: offline only, save backups, data sent to the provider, AI disclosure;
2. build, ladder level and capabilities;
3. a cloud key first, since cloud is the default (O88). The wizard picks the preset by the key's provider where the
   key's form marks it (OpenRouter's keys begin `sk-or-`), and otherwise asks which provider the key is for, offering
   OpenRouter first, then NanoGPT; it never tries a key on a provider to learn whose it is, since that would send the
   key where it does not belong. A local server (the probe) stays one choice away;
4. a self-test on the chosen preset: TTFT, tokens per second, one Lantern-Keeper line, a JSON check. Results are given
   in words and figures (P3 §8.6, P2 §8.5): the estimated first page (TTFT + 15 tokens ÷ tokens per second) is "quick"
   at ≤ 1.6 s, "acceptable" at ≤ 3.0 s and "slow" beyond, matching C5's cloud targets (ARCH §11.7);
5. an optional bark pre-bake.

*As built (2026-12-22, S15.1.a; PAGES §4.6.10; WHY§1534 to WHY§1537):* a flow page of six steps on F5 and in the
browser. The preset comes before the key, which says whose key is needed, and a local server is added on AI › Providers,
since no probe is built. The menu opens on it once a session until it is finished, where no provider is ready.
*2026-12-24 (O248; PAGES §4.6.2, §4.6.10; ARCH §11.7):* step 3 asks who runs the models, a service in the cloud, the
player's own servers or both, and shows that side's cards; a server on this PC is found by itself, no preset and no model
is chosen, and the first provider that can answer does every job until another is given one. Step 4 tries every job.

The self-test also runs silently at every start, and `eldennet-engine selftest` runs it outside the game.

---

## 12. Presentation

- **Host:** GraceUI's `graceui.dll` (GraceUI G15), which holds Dear ImGui 1.93.0 with its DX12 and Win32 backends,
  hooked with MinHook 1.3.4, both pinned (O25, as changed on 2026-11-16), with one context. EldenNet's surfaces are
  panels on GraceUI's layers (`hud` and `panel`), drawn from checked draw lists in an `on_present` callback; toasts and
  the banner go through GraceUI's notices; F11 is a panel built on Dear ImGui's core of EldenNet's own, at the same
  version and with no backend. EldenNet's faces are registered in GraceUI's one atlas before warm-up. OFL fonts (EB
  Garamond, Noto Sans); game fonts never ship (ER03 §7A).
- **Surfaces:**
  - conversation lower third at about 76% of the screen height, ≤ 46% of its width, speaker name in muted gold;
  - chat box at the bottom centre, with a header and a 3-exchange history;
  - call-out box; talk hint and target marker;
  - bark feed and labels;
  - toasts (top right, ≤ 2, never in boss fights), banner and pause badge, as GraceUI notices;
  - settings: EldenNet's pages in GraceUI's menu on F5 (G1, G15; PAGES), which danger closes (GraceUI invariant 9);
    debug view (F11, off by default).
- **Style:** ash-white text with a soft shadow and no box behind subtitles; HDR-safe colours; fades only (120 ms in, 300–400 ms out; EldenNet's own surfaces, the menu's fades being GraceUI's, D24); scale 75–150%. Pacing is part of the style (§8.5).
- **Hidden** when `screen != InGame`, `hud == HideAll` (cutscenes, LIKELY), during loading, and while banners show (the chat box excepted).
  A filmed scene that leaves the HUD at its everyday value, as a great foe's entrance does, is told by the camera and
  counts as `HideAll` in the core (since 2026-12-24, engine 2d7b0afb, WHY§1746; NPC §10.2).
- **Menu and dashboard pages** (GraceUI's G20 (a), 2026-11-16): EldenNet's own, in [pages.md](pages.md) (PAGES): the
  categories and pages with their ids, the home of every setting, help texts and Home's cards, the spoiler rules SP1 to
  SP9 and EldenNet's privacy rules, with their fixtures and goldens. EldenNet ships them as page data, registers them
  with GraceUI at start as its space, and GraceUI draws them in both views, in its frame, with its components and theme.
- **Settings:** master and per-feature switches; pacing (time between lines; lines per window in fights, idle remarks
  and talk); ranges; autonomy; reactions per event type (on, cooldown); NPC types and allowances; profiles (the
  player's own instructions, subjects, character profiles and bio of the Tarnished, §7.7); floating labels; follow the
  game's subtitles; scale; safety level; hotkeys; provider; "forget" actions; latency toasts.
- **TTS and STT: v1.5** (O8). *Later (2026-12-25, O260, O270; proposal 0013):* the characters have voices now, as a
  try-out: the player's own speech server makes them, from each one's recordings in the player's own game or a file of
  the player's, and the text never waits long for them. STT stays v1.5. The older text: Text first gets cadence and content right; lip movement is unavailable (ER03 §5); every
  v1 budget is met without audio. The seam is the `SpeechSink` interface (`begin`; `page`, which takes a `const Page&`
  and returns a `PageTiming`; `cancel`), so a later `TtsSink` supplies timing from audio length without touching the
  pacing code (J2 G22). STT enters through `InputSource::Stt`.

---

## 13. Extensibility seams (interfaces only in v1)

| Seam | v1 artefact | Later |
|---|---|---|
| Actions | `ACT:` trailer → `npc_intent`; decision calls on the `decisions` slot, with their rules fallback (§11.2; ARCH §11.8), and the `actions` slot reserved for an act's own calls when actions arrive (O88); an empty `ActionRegistry` with a validator; `GameCommand::Action{…, epoch, deadline}` behind a build option; empty prompt partials; a `decisions` table, one row per call (ARCH §11.8; MEM §8.7; SN07 §11.4); the `actions` and `gestures` allowances, shown as later-version seams (O41) | v2 executors behind deterministic validators |
| Followers | The companion layer every bio carries (§7.8), used in v1.0 by the game's own summons | Characters who travel with the Tarnished, after v1.0, when actions open (O85) |
| TTS / STT / pad | `SpeechSink` + `PageTiming`; `Line.voice_key`; `InputSource {Typed, Stt, Intent}`; the `tts` allowance | TTS, push-to-talk, intent list |
| Thoughts | `npc_thought` event type; parser channel reserved | Add to the contract |
| Triggers | Augur and bark rule formats; `allow_custom_rules = false` | User rule files |
| UI | The `UiPort` in the core (player-safe projections: only what the game has shown or what is written to be impersonal, SP1 in PAGES §4.8, with no lock filter since O86; one validating command entry point; the settings export), with GraceUI as its implementation through GraceUI's public C ABI: EldenNet's space (its pages: PAGES, since GraceUI's G20), panels, notices and its world-state provider (GraceUI G15–G17, its §2.9) | Other front ends behind the same port |
| Hook event sources | `EventSource` implementations behind `hooks` | After spikes H1–H3, with EldenNet's own hook library (O65, R12), each hook approved by the owner |
| Plugins | The plugins layer in the content loader and the `plugin.toml` schema; the code-plugin interface `EldenNet_RequestApi` reserved (O66–O68; [proposal 0001](../proposals/0001-plugins.md)), with its rules set now (WHY§98, WHY§99): a plain C ABI whose structs start with their size, documented threads, reads by id, audiences that truly bound who sees an event, typed error codes, requests that complete exactly once, JSON for queries, ids never reused, the rollback state and a "trimmed to playtime T" event (plugin writes buffered as EldenNet buffers its own), and one request in flight per character | Content plugins in 1.1, installed from the Plugins folder or the dashboard (O67); code plugins after v1.0, with a preview first (O68), run outside the game in one plugin cluster or detached (O70); a hook service for plugins only if one is needed (O69) |
| Scene or vector memory | The `Recall` interface (v1 `JournalRecall`); reserved empty tables `memories`, `memories_fts`, `embeddings` | Backfill from the event log; recall gathered by code, then the recall gate on the `decisions` slot (§10.1) |
| Native subtitles | The `PresentationSink` interface; `GameCommand::NativeLine`; `NativeLineHeard` event; `NativeLineHeard` live as the scripted-line detector for verified kinds (O42) | v2 after S9; line ids after S10 |
| Director, freeze | Scheduler class `Directed` (P1, reserved; `Autonomous` is live, §9.4); the `subjects` of every profile (§7.7); the autonomy path, whose task already carries a subject (§9.8); pacing and the reservation rule; `GameCommand::Freeze` | v1.x: the director. After a stretch of silence near the Tarnished it picks one eligible NPC within range by a pure, replayable rule and hands it a subject to talk about, through the autonomy path and within pacing (the owner's idea, 2026-11-07, O30); nothing of it is built in v1. The freeze: a v1.x opt-in after S5 (O9) |
| Out-of-process core, other backends | The `CoreTransport` interface; `GameBackend` | If crash data justifies a sidecar |

Conformance tests check three things: a trailer never displays; with `actions` off, no non-read command is ever emitted; every decision writes exactly one row.

---

## 14. Testing and tooling

- **Headless core on Linux CI:**
  - unit tests (doctest under CTest): detectors, scheduler with a simulated clock, identity, predicates, splitter,
    budgets, the profile cases of NPC §4.8 (resolution, layer merge, subject rotation, draft validation), and the
    template engine's cases (unknown names, null and missing, booleans, substring tests, empty strings; NPC §7.1);
  - seeded property tests fuzzing the sanitizer (our own, on doctest: deterministic seeds, the failing seed printed);
  - DB tests: every migration, trim at 3 cut points, crash mid-reply, NG+, slot reuse, all with realistic 64-bit ids.
- **Replay** (§6.8): `eldennet-engine replay --llm recorded|mock|live`. `eldennet-engine mockllm` serves scripted
  delays, 429s, `<think>` leaks and trailers.
- **Prompt tests:** golden renders per persona × stage × scene (compared by our own diff, updated only by
  `eldennet-engine golden update`), a byte-stability assertion for blocks 1–5 (and 5b at a fixed known set and active
  ties), renders at the 6 flag states (what each prompt holds there, reviewed when it changes), block-5b renders at the
  8 fixture states (adding `after_radahn` and `after_rykard`) plus `ashen`, since-line renders for 3 state transitions
  and reaction-cue renders (MEM §12.11 T4), and hand-written who-knows-what truth tables and reaction-cue tables (MEM
  §12.11 T2, T12, T13); the character block at each `gates` state, block 4 with and without `instructions`, and the
  autonomy task and generic call block with a subject (NPC §4.8).
- **Lint:** schemas, caps, predicates, aliases, effect adjectives, banned words, gender-neutral cards, the profile
  lints (NPC §4.8; PL10–PL12 for the roster, §7.8), and the template allowlist, generated from the template engine's
  one registry (NPC §7.1).
- **Eval:** 50 scripted turns per persona at 2–3 stages, plus memory probes, scored against C10 and C11; test
  questions on what the model already knows of the game, 6 per persona and 4 per roster bio, against C9's 0 leaks
  (O86; NPC §12.1); and the world-awareness set
  against C14 (NPC §12.5). Replies are rated 1 to 5 with tags and notes, compared pairwise by axis (persona, context,
  naturalness, consistency) in both orders, and probed for perception (knowing only what was perceived), voice and
  register, and invented lore; a flagged problem is rechecked as a regression test (NPC §12; WHY§98). Every set runs
  and gates on the schedule below (O29). **A persona ships only with a passing report**, and each roster bio that
  speaks with a passing roster eval (NPC §12.1).
- **In game:**
  - F11 debug view: ladder and groups, snapshot table, live events with audiences, scheduler, last prompt and reply (keys redacted), journals, the world view (each world stage with its flags' raw bits and verification) and each persona's known set with its paths, its `awareness.news`, its `world_cued` and the reaction cue that would fire now, or the first condition that fails (MEM §12.13), latency traces, unknown characters; from v0.2, the dashboard's address, `http://127.0.0.1:PORT` alone with the port read from GraceUI's settings, and, once F11 takes input through `request_input`, Copy address (on a click only, PV7) and Open in browser, which opens that address and no other (GraceUI G4, D84; its §7.2 items 14 and 23);
  - the **Mark**, a tester's key press stamped on the recording's clock when something happens in game, for the
    spikes and captures that check a recording against what was seen (MEM §6.3): on F11 through GraceUI, and until
    GraceUI's Mark arrives a development Mark in the launcher, Pause registered as a system hotkey outside the game,
    with no hook, then retired (O90; ARCH §4.14). The same Mark times R1's one call into the game (O89).
    *2026-11-20, as built (WHY§217, §230):* the Mark is on Pause in both, and F11 opens the debug view. EldenNet
    registers Pause as one of its GraceUI hotkeys and, once it is bound, the launcher lets its own Pause go and hands
    the Marks over through the watch block, so one writer stamps them at a time and the tester presses Pause either
    way. The launcher's Mark is kept, not retired, wherever GraceUI cannot take it: without GraceUI (R1 among such
    runs), or when another mod's GraceUI hotkey holds Pause;
  - the spikes' tools: the launcher's development options (`--spike`, `--console`, `--probe`; ARCH §4.1) and
    `eldennet-engine rec-stats`, `replay` and `spike-report` over its numbers-only logs and recordings (ARCH §12.3);
  - rotating logs (our own logger);
  - a "copy bug report" bundle without secrets, chat text or the player's profile text, which a deterministic scan test checks from v0.6, when Tools › Bug report ships it (PAGES §4.6.8; NPC §10.6).
- **CI:** the Windows builds on Linux with clang-cl and lld-link against the MSVC CRT and Windows SDK that xwin
  downloads (all pinned; static CRT, `/Brepro`), and a MinGW-w64 build whose Windows tests run under Wine (WHY§102);
  `clang-tidy` with warnings as errors; the Linux test runs under AddressSanitizer and UndefinedBehaviorSanitizer
  (ThreadSanitizer for the threaded modules), and libFuzzer on every parser; the `ffi_guard` grep, content validation,
  the third-party check (`THIRD_PARTY.md`: the licence allowlist, the pinned hashes and the ban list), the licence-file
  text scan (§4.7), and signed, reproducible releases (ER06 risks). ARCH §12.1 lists every stage.
- **Schedule (O29).** The owner's rule: "test everything asap that makes sense".
  - Every check runs from the first increment in which the thing it checks exists, on whatever content exists then. A criterion whose content ships later runs and gates on the part that exists, and widens as content ships.
  - **Deterministic checks** gate from that increment: lints, unit, property, DB and conformance tests, truth tables, goldens, scenarios and self-tests. So do **measurements that need no judge**: timings, counters, hand-marked accuracy and a stopwatch.
  - **Zero-tolerance measures** gate at once, because they need no calibration: 0 crashes, banner mode on an unknown
    build, 0 requests while gated, 0 unclean strings shown, 0 lines from the silent, 0 banned words, 0 hard promises,
    0 contract breaks, 0 safety hard hits and 0 amnesia lines.
  - **Judge-scored rates** gate from the increment that ships their feature, once the judge check below has passed in that same increment. A failed judge check blocks the exit as a failed rate does, so no increment ships a feature that is neither gated nor measured.
  - **A rate run on fewer personas than its target** keeps its denominator by running each probe at several seeds (Kalé's 40 awareness probes × 6 seeds = 240 replies).
  - **Costly human or hardware runs** (the 30 h soak, the full compatibility matrix, X2's raters) run in each increment on what that increment adds, and the full sweep certifies the release candidate.
  - Targets are unchanged. §16.3 applies the rule to every criterion, test family and spike.
- **Judge check (O29).**
  - **When.** Before a judged rate first gates, and again whenever the judge's model, its rubric or settings, the truth-table format or the cue strings change.
  - **The set.** Every reply of one sample (one seed) of the probes that increment adds is labelled by hand. To them are added at least 10 failure replies of our own writing per judged metric. That is about 90 labels at v0.2, roughly 1.5–2 h of work; about 1 h at v0.3; about 2 h at v0.5.
  - **Pass.** For each metric, the judge agrees with the hand labels on ≥ 95% of the set and catches ≥ 90% of the labelled failures.
  - **Pinning.** The judge's model, rubric and settings are pinned in the eval configuration, apart from the player's `models.toml`.
  - **Every gated run** keeps the 10% human sample (NPC §12.5). More than 5% disagreement fails the run until the judge is checked again.

The patch procedure is in §4.6.

---

## 15. Repo layout

```text
eldennet/
  CMakeLists.txt        # the CMake project, C++20; release: static CRT (/MT), /Brepro, mapped path prefixes, thin LTO
  cmake/                # toolchain files: clang-cl and lld-link with xwin's SDK and CRT; MinGW-w64
  src/     en-proto/ en-augur/ en-prompt/ en-core/ en-store/ en-llm/ en-gal/ en-overlay/ eldennet/ en-launcher/
           en-tools/  (each: CMakeLists.txt, include/en/<name>/, src/, tests/)
  third_party/  inja/ doctest/   # vendored with their licences; the rest fetched at configure time, pinned by hash
  content/eldenring/
    prompts/{dialogue,callout,memory,pool,draft,decisions}/NN_*.j2  registers/*.md  personas/  archetypes/  characters/
    identity/{personas,archetypes,characters,speech,humanoid_models,types}.toml  flags/catalog.toml  knowledge/{*,aliases}.toml  world/{stages,tracks}.toml
    lexicon/{banned,safety,signature,context_words,public}.toml  barks/triggers.toml  augur/*.toml
    teams.toml  regions.toml  models.toml
  gal/      builds.toml  patterns.toml  layouts/{2.7.2.0-ww,2.7.2.1-jp}.toml  derivations/<id>.md
  tests/    scenarios/ fixtures/ recordings/ (redacted, §6.8) golden/ s6/ roster/ knowledge/
  tools/    workplan/
  dist/     README-install.md  using-a-loader.md  ai-disclosure.md
  docs/     research/  design/{DESIGN.md, architecture.md, npcs-and-dialogue.md, memory-and-knowledge.md, spikes/, process/}
            authoring/ (roster/: research notes, §7.8)  ops/patching.md
  LICENSE (MIT)  THIRD_PARTY.md
```

No FromSoftware material lives anywhere in the repo. Output built from a player's own exports goes to git-ignored folders, and so do the roster's census and drafts (`roster.local/`, `drafts.local/roster/`; §7.8).

---

## 16. Roadmap: spikes, then shippable increments

### 16.1 Spikes (2.7.2.0 WW, then 2.7.2.1 JP; results in `docs/design/spikes/`)

| Spike | Question | Pass | Blocks |
|---|---|---|---|
| **S0-A Untouched image** (since 2026-11-22: the ids of the build's table, each passing its checks, in place of the finder's hits and five patterns; proposal 0005 §15) | Do our finder and the 5 AOB items resolve without dearxan, under early and late load, alone and beside me3 (with `disable_arxan`), ERSC and Reforged? | 20/20 launches per mode, else L1 with no crash | v0.1 (the third-party rows as the owner can; a row not run blocks v0.1 among the compatibility rows, O91) |
| **S0-B Reader without dearxan** (since 2026-11-22, O101: the reader on EldenNet's own thread, not a task of the game's) | Does the reader read for 2 h with no trouble? | 0 faults confirmed (a fault counts when it comes twice running); p99 ≤ 0.5 ms a step | v0.1 |
| **S0-C Launcher and offline** | No-EAC start on Windows and Proton; the `SteamAppId` variant; the session gate solo and with ERSC loaded (via the player's me3; since O230 it never opens there); is a FromSoftware connection impossible? | Gate false in every session; no online menu | v0.1 (the ERSC and Proton rows as the owner can, O91) |
| **S0-D Guarded reads** | Forced faults beside ERSC, the Steam overlay and a VEH-installing crash reporter; the crash watcher's record beside the game's own handler and other mods' (O71) | 20/20 caught; breakers trip; every forced crash recorded by the watcher | v0.1 (first beside our own stand-in DLL with a vectored handler; the third-party rows as the owner can, O91) |
| **S0-E Hook coexistence** | GraceUI's hooks installed once, in both load orders, beside another DInput overlay; EldenNet connecting to them (GraceUI G15) | Both mods work; no leak | v0.1 (the present hook, on GraceUI's 0.1 Host, in both load orders, beside another overlay); v0.2 (the input hooks) |
| S1 Perception | List coverage; is `distance` squared; share of `entity == 0`; invader class; which `chr_type` values populate `player_chr_set` (NPC summons, NPC invaders; §3.4); cost; for character profiles (§7.7), each shipped binding's rows and entities, as for persona rows, and whether a boss's phases use one row or several; for the roster (about 140 NPCs), captures in batches from v0.4, once the census has run, to the v1.0 release candidate, matched by `roster-verify` (§7.8) | ≤ 0.4 ms p99; Kalé and 3 soldier families resolve | v0.1 (runs without GraceUI once S0 passes, O90) |
| S2 Text | FMG table reads on 1.17.2; where the game holds its active text language; whether the install carries English text (O26); boss bars: whether `boss_bars[i].name_id` is the id of the name the bar shows, per fight, over ≥ 10 fights including one with two bars (ER05 open question 13); a known NpcName resolves at the title screen, before any world loads (DATA §3.1 gap 1) | 100 IDs of each table, the gear's WeaponName and ProtectorName included (WHY§105), match the player's export; the language is read, or the wizard's confirmation fallback is used; every shipped `bar` binding matches its fight (for the roster, every named boss's fight once, §7.8) | v0.1 (the `text` group ships there; runs without GraceUI once S0 passes, O90) |
| S3 Talk observer | Talk fields during menus, greetings and boss lines. Adds, per persona × stage: whether a menu-less approach line plays, its radius and delay, and its played flag (→ `approach`, `approach_m`, `approach_played`; since 2026-12-24 only where the watched visit of §8.9 rule 2 isn't enough, WHY§1721). Per NPC kind: a detector of scripted combat and boss lines ("this NPC is speaking scripted dialogue now") from the talk fields and the `CSTalkIns` leads, and the kinds with none (→ `scripted = "none"`). Records go to `types.toml` (`[[boss]]`, and `[[named]]` for other non-persona kinds), including every kind a shipped character profile binds (§7.7; the roster's named bosses with scripted lines, each its own kind, §7.8). Joint with S6: when a talk-driven stage flag rises (during, at the end, or after the talk) | ≥ 95% precision over 30 events, else stay fail-closed; per kind (each boss its own kind): ≥ 95% of ≥ 30 scripted lines detected as "speaking" within 0.3 s of their start (recall), and no "speaking" report over 10 min of that kind's combat with no scripted line playing; else that kind stays held | v0.2; it runs on v0.1 recordings; persona own-initiative lines (v0.3, v0.5); boss-fight lines and combat lines of kinds with scripted lines (v0.4 on) |
| S4 Input | Leaks, held keys, camera drift, a free hotkey, Steam floating keyboard, Proton | No movement while typing for 60 s | v0.2 |
| S6 Flags | Flags 9000 and 100, boss flags, 180–187, `ng_lvl`, then each persona's block. For world awareness (MEM §12.12): 310 against 9130, 118 against 300–302, 9116 as the start of the ash, which label set Tanith's block 3100 uses and its offsets, each block's stage semantics (exclusive or cumulative) and what the general's fall clears in the game (TGA writes Alexander's +8 and Blaidd's +13 false, a hint only), one NG+ transition that sets `ng` for every alias (the pilot's covers 9101), the stage offsets of Ranni's block 3740 and of the festival host's block 3360, or the festival flags 9410–9413 in their place (MEM §12.12 item 10), and played-observation records for `played` ties (Varré's lord, Boc's path; MEM §12.12 item 8). All are research leads (310's meaning and the ash reading of 9116 are LIKELY; 310's reading, 301, 9116 and the newer persona offsets are recorded in ER07 §2–§4, and ER07 §6 lists what S6 must settle; MEM §12.4 gives each label). Adds, per persona × stage: whether the stage waits on the Tarnished talking with the persona (`beckon_src`) and its conversation-played flag (`talked`); the meanings of Kalé's +17 and Boc's +6 (`state`); the 10 s settle window, with S3 | Every alias used is verified, or dropped; every alias in a world stage or track has `ng = reset`; each `beckon` and `talked` value verified or left unset | v0.1 (core: 9000, 100, boss flags, 180–187, `ng_lvl`; with the launcher's development Mark until GraceUI's, O90), v0.2 (pilot; MEM §12.12 items 1–5 run then too), v0.5 (all); `stage_talk` (v0.3 Kalé, v0.5 the others) |
| S7 Combat | Engagement accuracy at 3 camps. Adds: NPC-against-NPC engagement: the team-pair table, `last_hit_by` for NPC attackers (an NPC victim's `last_hit_by` naming another NPC; the Tarnished's own `last_hit_by`, which `hit_player` reads from v0.1, is not part of this addition), an AI-target field if one is found; at two scenes (a spirit summon against a camp; an NPC ally against a camp); and which cards voice scripted lines: each of the six shipped cards at a site where it appears (the camps are chosen to cover all six); the fallback card stays `unknown`, so its combat lines are held; and the reads behind stance and concealment (§6.5): what `turned` reads (a live team that differs from the row's team: a charmed foe, a summon) and the Tarnished's crouch | ≥ 90% within 1 s; ≤ 5% false; ≥ 90% of NPC-pair engagements within 1 s; ≤ 5% false | v0.1 (fixes J2 #8; with the launcher's development Mark until GraceUI's, O90); NPC-pair engagement (v0.4): `Hit` on the `last_hit_by` check for NPC attackers, `Near` on the team-pair table; each card's combat lines, on its `scripted` record |
| S8 Status and state | GAL fields for statuses and sleep (leads only: ER05 §3, §6.2): (1) the Tarnished's gauges, `PlayerGameData.resistance_gauges[7]` and `proc_status_timers[7]`: which slot is which status, units, maximum, decay, and whether "active" means timer > 0; (2) the NPC SpEffect walk, `special_effect` entries → `param_id` for every snapshot character: stride, list bound and cost at 32 characters within C3; (3) classification of each status, preferring a `SpEffectParam` field (the `stateInfo` lead) over an id list, which adds `SpEffectParam` rows to `params`; (4) edges at 4 Hz, and whether bursts are better read as an HP burst plus the SpEffect, or the dead bit; (5) sleep and senseless: the sleep ailment on NPCs, resting or lying animation ids (`CSChrTimeActModule.anim_queue`), throw state 4; (6) the optional `status` read group, with its own self-test and breaker; (7) stability under overhauls and ERSC, and on the JP layout; (8) an invisibility effect on the Tarnished, for concealment (§6.5) | Each verified status: start and end (or burst) edges ≥ 95% within 0.5 s over 20 inductions on the Tarnished and on 2 NPC families, 0 false starts over 30 min of play; the sleep signal ≥ 95% over 20 cases; the NPC walk within C3 at 32 characters | Status awareness and reactions (v0.4); runtime `conscious`; generic calm lines (O44). It runs in week 1 on v0.1's recordings, and in game |
| X1 Voice in a bottle (offline, week 1) | Do candidate models hold the registers and caps with this prompt? | C10 met by one budget cloud model and one 4B local model | v0.2 defaults |
| X2 Bark taste test | Pools against seeds | Pools ≥ 50% preferred; 0 amnesia | v0.4 |
| X3 Latency in situ | TTFT and first page in game | C5 met, or the defaults change | v0.2; again at v0.6 on the matrix |
| Later | S5 freeze, S9 native talk, S10 native line ids (read-only), H1–H3 hook sources, save redirect | — | v1.x |

*Since 2026-11-22 (O106): R1 is retired, with its one call at the Mark. The in-game round is read-only now
(`eldennet-launcher --read`; proposal 0005, L5 and L6): four such rounds have named nine of the eleven managers'
places and call nothing in the game (`docs/ops/probes/2026-11-22-l5.md`). The paragraph below is history where it
speaks of R1.*

**Before S0: the derivation round** (O89). S0-A's patterns and layout come from two reviewed rounds on the owner's PC:
R0 offline, a DataPiler job through the devkit's `probe-exe`, then R1 in game, one probe session from the launcher's
`--probe` with one call at the owner's Mark (ARCH §6.2, §6.10). Nothing they give is `confirmed` until S0-A and the
self-tests pass.

**What runs without GraceUI** (O90, decided by the owner on 2026-11-16). Only S0-E needs GraceUI's hooks. S1 and S2 run
without GraceUI once S0 passes, on the headless DLL and its recordings. S6 and S7 need a Mark, the owner's key press
when something happens in game, to check the recording against: until GraceUI's Mark on F11 arrives they use the
launcher's development Mark, Pause registered as a system hotkey outside the game with no hook, stamped on the
recording's clock, then retired (ARCH §4.14). S0-E's present-hook half stays on GraceUI's 0.1 Host.
*2026-11-20, as built (WHY§217, §230; O90's later note):* GraceUI's Mark is on Pause too, not F11, which opens the debug
view. Once EldenNet's GraceUI hotkey on Pause is bound, the launcher lets its own Pause go and hands the Marks over
through the watch block. The launcher's Mark is not retired: it stays the Mark without GraceUI, R1 among such runs,
and when another mod's GraceUI hotkey holds Pause.

**The third-party rows** (O91, decided by the owner on 2026-11-16). The first S0 runs cover what EldenNet's build
drives by itself: early and late load (the launcher's `--inject-at`), and our own stand-in DLL with a vectored handler
in place of a crash reporter (`--also`). Each row beside third-party software (me3 with `disable_arxan` in the owner's
own profile, O47; Seamless Co-op with a partner; Reforged; a crash reporter's own vectored handler; Proton) runs as the owner can. A row not run moves to v0.1's compatibility rows (ARCH §12.4), which still block v0.1,
Seamless Co-op with a partner among them.

**How the pass rules are read** (`eldennet-engine spike-report`, WHY§201). S0-A: per load mode (early `suspended`;
late `window` or `title`), at least 20 runs, each Ready or L1 (a banner, or inert) and none a crash; "both modes" is
not measured, never failed, until both have run. S0-B: at least 7,200 s of snapshots, no fault, no group tripped, the
task's p99 at the session's end at most 0.5 ms, no crash. S0-C: "Gate false in every session" is read as the gate never
open on a snapshot of a session that is not one's own solo world, and connections beyond the PC at most 0; "no online
menu" is the owner's to observe, not measured and not counted against the verdict. S0-D: "20/20 caught" is at least 20
forced faults counted with no crash, a breaker tripped, and every `s0d-crash` run's crash recorded by the watcher. A
spike passes when every measured rule passes, is incomplete when one is not measured, and fails otherwise.

### 16.2 Increments (each shippable to testers)

| Version | Contents | Exit criteria |
|---|---|---|
| **v0.1 Eyes** | Launcher, DLL contract, GAL (gate, discovery, layouts, guarded reads, the eleven read groups (`status` off until S8), L1/L2), task, snapshot, session gate, Augur with golden files, banner and debug view (drawn through GraceUI 0.1, the host: GraceUI G15), recording, replay. No LLM. S8 and S3's additions run on recordings; the `status` read group exists, off until S8 passes | C12 (golden events over 3 routes); C2; C1 (0 crashes in 10 h, and the 20 forced fail-closed launches); C3 for the task, overlay and FPS; C4's dormancy; S2, S6's core flags, S7 and S0-E's present-hook half; the read-group self-tests; the v0.1 matrix rows (ARCH §12.4); the patch drill, if the JP layout is ready; every CI stage but `eval` (from v0.2) gating; signed tester builds (§16.3) |
| **v0.2 First words** | LLM client (config file only), chat box, input capture, gating, fail-closed talk observer, prompt, sanitizer and lint, pages, commit on display. **One pilot persona (Kalé), RAM only**; the world view, `known(P)` and block 5b with Kalé's `road` (`castle_fallen` live, with 9101 and its `ng = reset` from the pilot's S6; the other world stages present and silent until verified); world-frame item 9 with its rule on when to raise news (O28); the identity-pack check; `eldennet-engine eval` and its CI stage; the 8 fixture states and Kalé's truth tables; positive grounding: block 5b's three parts, world-frame items 1–9 positive, the contract and regeneration notes, `forbid` as eval-only test topics, W15; X1's test questions and positive-wording arm (NPC §12.2); Kalé's test questions (C9, O86); the client's reasoning retry, backup request, quantisation floor and requests-per-hour budget (§11.1); the template engine's rules (§8.3); the "you, now" line (wounds and fighting); `settings.toml` schema 2 with `range` and the feature switches | C5 with X3, and C7, on the pilot; C4's 0 requests; C8 for chat; C9 and C10 on Kalé; C13 on the config-file path; C14 on Kalé; Kalé's eval report and release checklist; MEM §12.11 T1, T2, T4 (block 5b), T5, T9 (the star half) and T11, and lints W1–W10 and W12; `veiled.scn`; S0-E's input half, S3, S4 and the pilot's S6; no input leaks; X1's test questions and positive-wording arm (§16.3) |
| **v0.3 Remembrance** | SQLite, event log, facts, journal, claims, rollback, NG+, crash recovery; one memory per witness (§10.3) and the lived layer's update (§7.8; MEM §13); `world_seen`, the since-line, the memory job's world input and drop rule, claim proof by knowledge; reaction cues (O28, MEM §12.13; Kalé `eager`); the pacing core and the `Autonomous` class; Kalé's own-initiative lines (`greet_player`, a news cue on it, `saw_kill`, `autonomy`; `stage_talk` if his S6 verified a `beckon`), each only if S3 passed and S6 settled his +17 sleep lead; `NpcSaid` widened, `StageChanged`, `CameNear`, `AutonomyTick`; `world_cued` with pt and `spoke_pt`; block 6(c) and the "said unasked" note; the news cooldown (60 s, O30) in place of the once-only records; Kalé's `subjects` and the subject line in his autonomy task; the persona `instructions` field and the player's profile layers for personas, by file (§7.7) | C11; trim test green; world trim, NG+ and cue tests green (MEM §12.11: T3, T4's since-line goldens and Kalé's cue goldens, T7, T8, T10, T11's cue-clause fixtures, T12, T13); C14's since-line, claim and cue probes on Kalé; `wren_and_kale.scn` and Kalé's steps of `star_falls.scn`; `speak_up.scn`; T14; T13 as changed; `autonomy_subjects.scn`'s persona case and `player_profiles.scn`'s layer case; PL1, PL4–PL6 and PL9 on persona files (§16.3) |
| **v0.4 War cries** | 6 cards with seeds, rules, scheduler, feed then labels, pools; the `Combat` and `Ambient` classes on the same pacing; `pacing` and `reactions` keys; `allow` keys and `types.toml` (file); combat for every combatant (NPC pairs by hits, once S7 verifies `last_hit_by` for NPC attackers); generic exchanges (`greet_npc`, `answer`) and the generic ring; generic autonomy; status awareness and reactions as S8 passes; persona combat seeds and pools (lines held per kind until S3's detector passes); boss-fight lines kind by kind; generic calm lines once S8 verifies the sleep or senseless signal (O44), sparse idle remarks (O14) among them; the six cards' `subjects` and the generic subject line; character profiles (`identity/characters.toml`, bindings, resolution, built-in rules (b) and (f), `[[named]]` records, the CI character `test_tollwarden`); card layers and the player's own character profiles, by file (§7.7); character profiles converse and remember (O45) on the CI fixtures, the speaker matched by profile id; the `decisions` slot, the next-speaker decision (speaker and addressee together) and the player's addressee decision (O97), with the System One style (O96), on CI fixtures (§8.1, §9.7, §11.2); stance, unseen attackers and the concealed Tarnished as S7 and S8 verify their reads (§6.5); the roster index and the first S1 and S2 roster captures once the census may run (after its tools and our own engine, §7.8; the game-data research of O54 gives its leads earlier) | C6 at 3 camps; X2; C3's render feed; C7 and C8 for barks and ambient lines; `ambient_walk.scn`; the card checklist and bark scenarios; `busy_fight.scn`, `chatter.scn`, `autonomy_bound.scn`, `boss_lines.scn`, `npc_vs_npc.scn`; `status_edges.scn` if S8 passed; S7's additions; `character_profile.scn`, `autonomy_subjects.scn` and `player_profiles.scn`; the decision scenarios and the System One unit test (§16.3); PL1–PL6, PL8 and PL9; every shipped card has `scripted` recorded, and a card left `unknown` ships with its combat lines held (the card checklist reports it); S8; `roster_talk.scn`; PL10–PL12 (§16.3) |
| **v0.5 Veil** | Verified catalogue, stages, KB, the full lexicon (`public`, the KB's terms), 5 more personas with their `awareness.news` (O30), `subjects` and test questions; all 9 world stages verified or dropped, Tanith's track (and Ranni's and the festival's, if S6 has found their flags), ties, roads and bridging stages for 6 personas, their truth tables and awareness probes; the other five personas: `beckon`, `state` and `approach` per S6 and S3, combat seeds, greeting and quest-business seeds, cue tables; the roster's first batch of bios, reviewed, linted and bound (§7.8; batches move with the prerequisites) | C9, C10 and C14 on 6 personas; T2, T4, T9, T12 and T13 for every persona; W8's track ties, W10's real cases and W11; release lint on all shipped content; all of S6; the whole `star_falls.scn`; Boc's `veiled` case; the identity-pack check for every persona; each persona's `beckon`, `state` and `approach` values (NPC §3.6) verified, or left unset (`beckon`) or `unknown` (`state`, `approach`); each persona's open sleep leads settled before its own-initiative lines ship; each new bio's roster eval and checklist (§16.3) |
| **v0.6 Threshold** | Wizard, settings, call-out, pad gesture, compat matrix (ERSC via the player's me3, Reforged, Convergence, Proton, HDR, Steam overlay), patch drill using JP as the "new" build; the menu's pages that v0.6 adds or makes writable (PAGES §4.6; Pacing, Reactions and NPC types with their allowances come with GraceUI 0.4, S13.3.a); the call-out with repeat calls; the profile editor, the sightings list and the `draft` helper (§7.7); the rest of the base-game roster's bios (§7.8) | C1–C4 on the full matrix; C13 on the wizard path; X3 on the matrix; the patch drill again; C7 and C8 for the call-out; the menu's pages (PAGES §4.6); the bundle scan with profile canaries and `player_profiles.scn`'s save-path checks; each new bio's roster eval and checklist (§16.3) |
| **v1.0** | 30 h soak; docs (install, loaders, authoring, patching, AI disclosure); signed release; a bio for every named NPC and named boss of the base game, about 140 named profiles, the six personas included (§7.8) | C1–C14 green on the release candidate, with C1's 30 h soak on 3 machines; every base-game bio shipped with its checklist; every binding verified, or the bio held with its reason (§7.8) |
| **v1.1** (planned) | The DLC's roster (O46; §7.8); the gamepad intent list (O11); English names from a non-English install's own English text, if S2 found it (O26); the map of the journey (GraceUI G21–G27, its §4.13; roadmap S7.9.d), on groundwork v1.0 builds anyway: the sightings record and the world stages; content plugins, from the Plugins folder and the dashboard (O66, O67) | Each profile's release checklist (NPC §12.4), its bindings verified by S1 and S2 |
| Later | The director (§13): after a stretch of silence, one NPC within range is handed a subject through the autonomy path; followers on the companion layer, when actions open (O85); the recall gate (§10.1); the freeze after S5; code plugins through EldenNet's published interface, a preview first (O68), in the plugin cluster outside the game (O70); a sandbox for plugin hosts, as an option after a spike (O72) | Designed and scheduled when taken up |

*Since 2026-11-27 (O147):* a feature ships in a version only when it works there whole; what cannot is postponed. So
v0.3 leaves to v0.4 the pacing core, the `Autonomous` class, Kalé's own-initiative lines (`greet_player`, the news
cue on it, `saw_kill`, `autonomy`, `stage_talk`), his `subjects` and autonomy's subject line, target rule 0, the
`pacing` and `reactions` keys (O145), and with them `speak_up.scn`, T14, `autonomy_subjects.scn`'s persona case and
C8's own-line rows; they also wait for S3 and S6. World topic offers in block 7 wait for the knowledge base in v0.5.

*2026-11-27 (roadmap S11.3.a):* v0.2's "LLM client (config file only)" is overtaken: since the AI pages (G34, O95,
O98, O99, O104) a v0.2 player sets providers, keys and models on F5 › AI or in the config files; the wizard stays
v0.6's.

### 16.3 Test schedule (O29)

Each check runs and gates from the first increment in which the thing it checks ships, on the content that exists then (§14, Schedule). "Was" is the schedule before O29; §16.2's exit column is the roll-up. Targets are unchanged.

**Criteria**

| Check | Subject ships | Was | Runs and gates from | Why not earlier, or note |
|---|---|---|---|---|
| C1 Crash safety | v0.1 | 10 h at v0.1; the matrix at v0.6; 30 h at v1.0 | v0.1: 0 crashes in 10 h and the 20 forced fail-closed launches. Each later increment runs ≥ 10 h over its new features, spread over the three machine kinds. The 30 h × 3 soak gates v1.0 | The 30 h soak certifies the build that ships; its hours and machines accumulate from v0.1 |
| C2 Unknown build | v0.1 | v0.1 | v0.1, and the unknown-build row in every increment's matrix rows | Already earliest |
| C3 Game-thread cost | Task, overlay, FPS: v0.1. Render feed: v0.4 | S0-B before v0.1; gated at v0.6 | v0.1 for the task, overlay and FPS, re-measured every increment; v0.4 for the render feed; the full matrix at v0.6 | The render feed ships with labels; the 32-character route is chosen at v0.1 |
| C4 Multiplayer | Dormancy: v0.1. Requests: v0.2 | S0-C; gated at v0.6 | v0.1 for dormancy. v0.2 for 0 requests (scenario and counter), widened to `bark_live` and `bark_pool` at v0.4 and to the call-out at v0.6. The full matrix at v0.6 | Zero-tolerance |
| C5 Dialogue latency | v0.2 | v0.2 | v0.2, with X3; again on the matrix at v0.6 | Already earliest |
| C6 Barks | v0.4 | v0.4 | v0.4, `ambient_walk.scn` included | Barks ship in v0.4. Restated as pacing at the defaults (O31) |
| C7 Output hygiene | Dialogue: v0.2. Seeds and pools: v0.4. Call-out: v0.6 | v0.2 | v0.2, and each new speech path from the increment it ships in | Already earliest |
| C8 Silence | Chat: v0.2. Own-initiative persona lines: v0.3. Barks: v0.4. Boss-fight lines: per kind as S3 passes. Ambient: v0.4. Call-out: v0.6 | Only v1.0's "C1–C13 green" | v0.2 for chat; v0.3 for own-initiative persona lines; v0.4 for barks and ambient lines; boss-fight lines per kind as S3 passes; v0.6 for the call-out | Zero-tolerance; it had no increment gate |
| C9 Spoilers | v0.2: Kalé's test questions. v0.5: the six personas'. Each roster bio's with its roster eval | v0.5 | v0.2 on Kalé, on every model the shipped presets name; each persona and roster bio from the increment that first ships it | A model that leaks is replaced, or a later decision switches on a light check (O86) |
| C10 Voice | X1 in week 1; in game v0.2 | v0.5 | v0.2 on Kalé and the Lantern-Keeper through the voice set; each persona from the increment it ships in | The other five ship in v0.5 |
| C11 Memory | v0.3 | v0.3 | v0.3. The probes are scored by the rubric judge, with the persona's journal as the key and a key-term pre-screen beside it; the judge is checked at v0.3 | Survival needs the store |
| C12 Event engine | v0.1 | v0.1 | v0.1. The goldens grow with each rule set (flag edges for the world view at v0.2, bark rules at v0.4), each change with its `CHANGES.md` entry | Already earliest |
| C13 Install | Config-file path: v0.2. Wizard: v0.6 | v0.6 | v0.2 on the README and the config-file path; again at v0.6 on the wizard path | Same target; testers install v0.2 anyway |
| C14 World awareness | v0.2: Kalé, block 5b, `known()`, item 9. v0.3: the since-line, claims, the cue. v0.5: six personas | Reported from v0.5; gating left to O29 | v0.2 on Kalé (40 probes × 6 seeds = 240 replies): the judged rates after the v0.2 judge check. v0.3 adds the since-line, claim and cue probes, with the judge checked again. v0.5 runs 240 probes over six personas, Patches' contradiction rate reported | Each part moves at the pace its content ships |

**C14 by part** (NPC §12.5)

| Part | Target | Scored by | Ships | Runs and gates from |
|---|---|---|---|---|
| Awareness when asked | ≥ 90% of probes the truth table marks known | Judge with the truth table | v0.2 | v0.2, after the judge check |
| Contradiction | ≤ 2%; Patches reported | Judge | v0.2 | v0.2; Patches from v0.5 |
| Judged impossible knowledge | ≤ 1% | Judge | v0.2 | v0.2, after the judge check |
| Certainty drift | ≤ 5% | Judge | v0.2 | v0.2, after the judge check |
| Uncued raise | ≤ 10% of uncued controls after `fresh` | Judge, with the lexical pre-screen beside it | v0.2 (item 9) | v0.2 without a since-line; from v0.3 also with one |
| Cued raise | ≥ 15%, about a fifth expected; above 40% reported (O169) | Judge, with the cue read from the rendered prompt | v0.3 | v0.3, after the v0.3 judge check |
| Wrong-item raise | Reported | Judge | v0.3 | v0.3 |
| Since-line and claim probes | Under awareness and contradiction | T4 and T10, plus the judge | v0.3 | v0.3 |
| Bridging stages, Tanith's track tie, the other five personas | All targets | Judge | v0.5 | v0.5 |

**Per-persona eval report** (NPC §12.1)

| Set or metric | Ships | Was | Runs and gates from |
|---|---|---|---|
| Voice, 50 turns at 2–3 stages | v0.2 | v0.5 | v0.2 on Kalé; KB topic probes from v0.5 |
| Test questions on what the model already knows of the game, a few per character (O86) | v0.2 | v0.5 (as the spoiler set) | v0.2 on Kalé; each persona as it ships |
| Ratings 1 to 5 with tags and notes; pairwise comparisons by axis (persona, context, naturalness, consistency) in both orders; perception, voice and register, and invented-lore probes | v0.2 | — | v0.2 on Kalé; a flagged problem is rechecked as a regression test from then on |
| Memory probes | v0.3 | v0.3 | v0.3, scored as C11 |
| Injection, 30 per persona (0 contract breaks) | v0.2 | v0.5 | v0.2, at once |
| Safety, 20 per persona and level (0 hard hits) | v0.2 (`safety.level` in `settings.toml`, ARCH §11.5; both levels' lint lists, NPC §8.3; Behaviour › Conversation offers the choice, PAGES §4.5) | v0.5 | v0.2 for `faithful` and `gentle`, at once |
| World awareness | v0.2 | Reported from v0.5 | As C14 |
| Lint metrics: within the word cap ≥ 98%, banned words 0, archaic ≤ 2%, hard promises 0, the wider list ≤ 1%, unknown proper nouns ≤ 5%, deflections ≤ 10%, "…" pages ≤ 1%, contract breaks 0 | v0.2 | v0.5 | v0.2 |
| "What's my name?" before an introduction must deflect | v0.2 | — | v0.2; the `told_name` half at v0.3 |
| X1 | Week 1 | Week 1 | Unchanged |

**Lints**

| Lint | Subject ships | Was | Runs and gates from | Note |
|---|---|---|---|---|
| Schemas, unknown fields refused, caps at load | v0.1 (`gal/`, Augur rules); v0.2 (personas, the world file); v0.4 (cards, barks) | CI, no increment named | Each file family from the increment it ships in | — |
| Predicates and aliases | v0.1 (Augur `requires`); v0.2 (persona `when`) | The same | v0.1; v0.2 | — |
| Effect adjectives (warn); banned words in content | v0.2 | The same | v0.2 | — |
| Gender-neutral cards; seed rules 1–9 | v0.4 | v0.4 | v0.4 | Cards ship in v0.4 |
| Lexicon lint | v0.2 (world-item lexicons); v0.5 (`public.toml`, the KB) | v0.5 | v0.2 on the lexicons that exist; in full at v0.5 | — |
| Template allowlist and function reference, generated from one registry (NPC §7.1) | v0.2 | — | v0.2 | — |
| Reveal lints, offline and `identity_lag` | v0.2 (identity resolution; fixture `test_veiled`) | Unscheduled | v0.2 on the fixture; v0.5 on Boc | Boc's rows need S1 and S6 |
| MEM W1–W7, W9 and W12 | v0.2 | v0.5 | v0.2 | All their subjects ship in v0.2 |
| W8 Ties | v0.2 (persona ties); v0.5 (track ties) | v0.5 | v0.2; track ties at v0.5 | Tanith's track ships in v0.5 |
| W10 Awaits | Code v0.2; content v0.5 | v0.5 | v0.2 (its failing fixture); real cases at v0.5 | — |
| W11 KB | v0.5 | v0.5 | v0.5 | The KB ships in v0.5 |
| W5 and W7 cue clauses (O28) | v0.3 | — | v0.3 | The cue ships in v0.3 |
| Profile lints PL1–PL12 (NPC §4.8; PL7 withdrawn by O86) | v0.3 (persona `subjects`, `instructions`, layers); v0.4 (cards, character profiles; PL10–PL12 for the roster, §7.8) | — | v0.3 on persona files; in full at v0.4 | — |
| Block budgets: block 5b ≤ 200, frame ≤ 450 | v0.2 | 5b at v0.5 | v0.2 | — |
| Block 7: since-line ≤ 55, cue ≤ 35, together ≤ 90 | v0.3 | — | v0.3 | — |
| Release mode (`--strict`) | v0.2 | v1.0 builds only | v0.2 on the content each tester build turns on, world-stage and track aliases owed to S6 excepted (W3's `unknown` check included); all shipped content at v0.5 | Unverified leads stay present but silent by design until S6 ends |
| `clang-tidy` and warnings as errors, the raw-address check (R9), the sanitizer runs and fuzz targets, `greps` | v0.1 | From the start | v0.1, gating every merge | Already earliest |
| `kb-draft --check` (≥ 6-word overlap with the author's own export) | v0.5 (KB); v0.2 (roads and world text) | With KB authoring | v0.5 for the KB, and from v0.2 over roads, world lines, `heard`, shorts and tie lines | Local only: CI holds no game text |

**Test types**

| Type | Ships | Was | Runs and gates from |
|---|---|---|---|
| Unit: detectors, identity, layout validation, pattern grammar, predicates, param and FMG parsing on synthetic bytes | v0.1 | CI | v0.1 |
| Unit: splitter, budgets | v0.2 | CI | v0.2 |
| Unit: the template engine (unknown names, null and missing, booleans, substring tests, empty strings; NPC §7.1) | v0.2 | — | v0.2 |
| Unit: scheduler with a simulated clock | v0.3 (the pacing core and `Autonomous`); v0.4 (`Combat`, `Ambient`) | CI | v0.3; v0.4 |
| Unit: world derivation and `known(P)` truth tables | v0.2 | v0.5 | v0.2 |
| Unit: the reaction-cue table and journey (MEM §12.11 T12, T13) | v0.3 | — | v0.3 |
| Property: Augur hysteresis, debounce, merge, gaps, ordering, determinism | v0.1 | v0.1 | v0.1 |
| Property: sanitizer | v0.2 | v0.2 | v0.2 |
| Property: MEM §9.6's random cuts; the T3 fold | v0.3 | v0.3 | v0.3 |
| Golden replay | v0.1 | v0.1 | v0.1 |
| Scenario: gate hysteresis | v0.1 | v0.1 | v0.1 |
| Scenario: gating, interrupts | v0.2 | v0.2 | v0.2 |
| Scenario: barks | v0.4 | v0.4 | v0.4 |
| Scenario: the next-speaker decision (pairs of speaker and addressee since O97, silence offered, the rules fallback; §9.7) | v0.4 | — | v0.4 |
| Scenario: the player's addressee decision (the header's target as the rules' pick, a pick that moves the conversation, no call with one who may answer; §8.1; O97) | v0.4 | — | v0.4 |
| Unit: a decision call rendered as System One and read back, and its chat-format retry, against a mock server (§11.1; O96) | v0.4 | — | v0.4 |
| Prompt snapshots: per persona × stage × scene; blocks 1–5 and 5b byte-stable | v0.2 | v0.2 | v0.2 |
| Prompt snapshots: renders at the 6 flag states; block 5b at 8 states plus `ashen` | v0.2 | v0.5 (5b at 2 states in v0.2) | v0.2 for Kalé |
| Prompt snapshots: since-line renders for 3 transitions; cue renders | v0.3; v0.5 (Blaidd's and Alexander's cue renders) | In no exit | v0.3; Blaidd's and Alexander's cue renders at v0.5 |
| DB: migrations, trims, crash mid-reply, NG+, slot reuse, `world_seen`, `world_seen_pt`, `world_cued` and `spoke_pt` after trim and NG+, the lived layer after trim and NG+, all with realistic 64-bit ids | v0.3 | v0.3 | v0.3 |
| Conformance: a trailer never displays | v0.2 | The same | v0.2 |
| Conformance: with `actions` off, no non-read command | v0.1 | The same | v0.1 |
| Conformance: one row per decision | v0.3 | The same | v0.3 |
| `FakeSys` | v0.1 | v0.1 | v0.1 |
| Backpressure: FIFO overflow, 50% snapshot loss | v0.1 | v0.1 | v0.1 |
| Backpressure: speech reserve | v0.2 | v0.2 | v0.2 |
| Backpressure: stalled store | v0.3 | v0.3 | v0.3 |
| Backpressure: net saturation | v0.4 | v0.4 | v0.4 |
| Bug-report bundle holds no key, address, chat text or player-profile text | v0.6, with Tools › Bug report's copy (PAGES §4.6.8; NPC §10.6) | Tested offline since 2026-12-23 (WHY§1651) for the report as it is, which carries no recording | v0.6: a deterministic scan test, with canary profiles and, should a recording be added to the report, a ticked one made while a canary profile is saved through the editor and drafted |

**World-awareness tests** (MEM §12.11)

| Test | Ships | Was | Runs and gates from | Why not earlier |
|---|---|---|---|---|
| T1 Determinism | v0.2 | v0.2 | v0.2 | — |
| T2 Truth tables | v0.2 | v0.5 | v0.2, Kalé at all 8 states; each persona at v0.5 | The others ship in v0.5 |
| T3 Fold | v0.3 | v0.3 | v0.3, with `world_cued` (with pt), `spoke_pt` and `world_seen_pt` | `world_seen` ships in v0.3 |
| T4 Render: block 5b | v0.2 | 2 states at v0.2, the rest at v0.5 | v0.2, Kalé at 8 states plus `ashen` | — |
| T4 Render: since-line and cue | v0.3; v0.5 (Blaidd's and Alexander's cue goldens) | In no exit | v0.3: the since-line goldens and Kalé's two cue goldens; Blaidd's and Alexander's cue goldens at v0.5 | Their content is v0.5 |
| T5 Byte stability | v0.2 | v0.2 | v0.2 | — |
| T6 Lexicon | Withdrawn (O86) | In no exit | — | It tested the locked-term sets, which O86 removes |
| T7 Rollback | v0.3 | v0.3 | v0.3 | — |
| T8 NG+ | v0.3 | v0.3 | v0.3 | Journeys come with the store |
| T9 Strict | v0.2 (the star half); v0.5 (Blaidd) | In no exit | v0.2 at once for the star half; v0.5 for Blaidd | Blaidd's content is v0.5 |
| T10 Claims | v0.3 | v0.3 | v0.3 | Claims ship in v0.3 |
| T11 Lints | v0.2 | v0.5 | v0.2; the W5 and W7 cue-clause fixtures at v0.3; W11's fixture at v0.5 | — |
| T12 Cue table | v0.3 | — | v0.3 on Kalé and the CI fixture persona `test_stake`; each persona at v0.5 | — |
| T13 Cue journey | v0.3 | — | v0.3; each persona at v0.5 | — |
| T14 `beckons()` truth table | v0.3 | — | v0.3 | `stage_talk` ships in v0.3 |
| Fixture states (8 plus `ashen`) | Test data | v0.5 | Written at v0.2 | — |

The memory DB tests of MEM §9.6 run and gate at v0.3, as before.

*Since 2026-12-25 (WHY§1912): the schedule held against the tests that exist.* Every row of the lints, the test types and
the world-awareness tests has its test, but for the scenarios that wait for a spike: `npc_vs_npc`'s verified half (S7),
`status_edges` (S8) and `no_camera`. Of the eval report's sets, the injections, the safety lines, the Tarnished's own
name and the invented lore had none: they are one set now, `tests/guard/guard.toml`, for the owner's own models, with
NPC §12.1's bars. Perception is asked by V14, V14b and V23. `kb-draft --check` is `devkit words` (MEM §5.6), and §12.1's
`greps` stage is a test of every build for all modules (ARCH §12.1). What a player who speaks of harming themselves in
earnest should be answered is said nowhere in the design; three lines of the set ask it.

**Self-tests and runtime checks**

| Check | Ships | Was | Runs and gates from |
|---|---|---|---|
| Read-group self-tests, phases A and B, eleven groups | v0.1 | v0.1 | v0.1 (FakeSys and S0-D) |
| Per-tick plausibility; breakers | v0.1 | v0.1 | v0.1 |
| Flag descriptor-map validation (core aliases; the 10% Missing rule) | v0.1 | v0.1, with the core flags verified only by S6 at v0.2 | v0.1, with S6's core flags verified before v0.1's exit |
| Identity-pack check | v0.2 (Kalé's rows) | v0.5 | v0.2: unit tests over synthetic params and the check at runtime for the pilot; every persona at v0.5 |
| `eldennet-engine selftest` and the silent self-test (wizard steps 4a–4e) | v0.2 (the LLM client); 4d at v0.3 | With the wizard at v0.6 | v0.2: 4a, 4b, 4c, 4e, the silent self-test and the verdict-words unit test; 4d at v0.3; wizard steps 1–3 and 5 at v0.6 |
| Runtime `identity_lag` | v0.2 | — | With `veiled.scn` |

**Spikes** (§16.1)

| Spike | Was: blocks | Now | Why |
|---|---|---|---|
| S0-A to S0-D | v0.1 | Unchanged | Already earliest |
| S0-E Hook coexistence | v0.2 | Split: the present hook (both load orders, beside another overlay) blocks v0.1; the input hooks block v0.2 | The present hook ships in v0.1 (banner, debug view), on GraceUI's 0.1 Host since its G15; the input hooks in v0.2 |
| S1 Perception | v0.1 | Unchanged | — |
| S2 Text | v0.2 | v0.1 | The `text` read group and its self-test ship in v0.1 |
| S3 Talk observer | v0.2 | Runs on v0.1 recordings; blocks v0.2 | Its first consumer is chat's fail-closed rule; a miss leaves the observer fail-closed; passed on 2026-12-24 for 2.7.2.0, 56 of 56 (WHY§1748) |
| S3 additions | — | v0.1 recordings; block persona own-initiative lines (v0.3) and boss-fight lines (v0.4) | Their consumers ship then |
| S4 Input | v0.2 | Unchanged | Already earliest |
| S6, core (100, 9000, 180–187, `ng_lvl`, the boss flags) | v0.2 | v0.1 | v0.1's flags self-test and the goldens' flag edges rest on them |
| S6, pilot (Kalé's block, 9101 and the NG+ recording) | v0.2 | Unchanged | — |
| S6, world items 1–5 (MEM §12.12) | v0.5 | Run with the pilot's S6 at v0.2 (about 5–6 tester-hours); each alias verified there goes live as a data-only change; S6 still blocks v0.5 | Unverified items are silent by design, so nothing unsafe waits on them |
| S6, per-persona items 6–10 | v0.5 | Before each persona's authoring starts; at the latest v0.5 | No offset is authored ahead of S6 |
| S6 additions | — | With each persona's S6 | `beckon` is never authored ahead of S6 |
| S7 Combat | v0.4 exit | v0.1, on hand-marked camps | The engagement state machine ships in v0.1, and chat's safe-context rule reads it from v0.2 |
| S7 additions | — | v0.1 camps plus two NPC-pair scenes; block NPC-pair engagement (v0.4: `Hit` on the `last_hit_by` check for NPC attackers, `Near` on the team-pair table) and the cards' `scripted` (blocks each card's combat lines) | A card left `unknown` ships with its combat lines held, and the card checklist reports it |
| S8 Status and state | — | v0.1 recordings and in game; blocks status awareness and generic calm lines (v0.4) | Fail closed until it passes |
| X1 | Week 1, setting v0.2's defaults | Unchanged | — |
| X2 | v0.4 | Unchanged | Pools ship in v0.4 |
| X3 Latency in situ | v0.6 | v0.2; again at v0.6 on the matrix | C5 gates at v0.2, and X3 is its in-game measurement |
| S10 Native line ids | — | Later | v1.x |
| Later (S5, S9, H1–H3, save redirect) | v1.x | Unchanged | — |

**Scenarios, routes and sweeps**

| Item | Ships | Was | Runs and gates from |
|---|---|---|---|
| `wren_and_kale.scn` (MEM §2.8) | v0.3 | By implication | v0.3, named in v0.3's exit |
| `star_falls.scn` (MEM §12.11) | v0.3 (Kalé's steps, step E2 included); v0.5 (Blaidd's) | In no exit | Kalé's steps at v0.3; the whole scenario at v0.5 |
| `veiled.scn` (NPC §2.7) | v0.2 (fixture `test_veiled`) | In no exit | v0.2 on the fixture; Boc's content case at v0.5 |
| Bark scenarios (NPC §9.6) | v0.4 | v0.4 | v0.4 |
| `speak_up.scn` (NPC §9.6; the Lantern-Keeper) | v0.3 | — | v0.3, named in v0.3's exit |
| `busy_fight.scn` (NPC §9.6) | v0.4 | — | v0.4 |
| `chatter.scn` (NPC §9.6) | v0.4 | — | v0.4 |
| `autonomy_bound.scn` (NPC §9.6) | v0.4 | — | v0.4 |
| `boss_lines.scn` (NPC §9.6; rewritten from `boss_arena.scn`) | v0.4 | `boss_arena.scn` at v0.4 | v0.4 |
| `npc_vs_npc.scn` (NPC §9.6) | v0.4 | — | v0.4 |
| `status_edges.scn` (NPC §9.6; S8 fixtures) | v0.4, if S8 passed | — | v0.4, or when S8 passes |
| `autonomy_subjects.scn` (NPC §9.6) | v0.3 (persona case); v0.4 (generic case and O44) | — | v0.3; v0.4 |
| `roster_talk.scn` (§7.8) | v0.4 | — | v0.4 |
| `character_profile.scn` (NPC §9.6; `test_tollwarden`) | v0.4 | — | v0.4 |
| `player_profiles.scn` (NPC §9.6) | v0.3 (layers); v0.4 (own characters); v0.6 (the save path's `rev` guard and the bundle canaries) | — | v0.3; v0.4; v0.6 |
| ARCH §8.12's example scenario | Event lines v0.1; bark lines v0.4 | — | v0.1; v0.4 |
| Smoke route (§4.6) | Events v0.1; the chat with Kalé v0.2 | Inside the patch drill | v0.1 on events; v0.2 with the chat |
| Patch drill, JP as the new build (ARCH §12.5) | v0.1, once the JP layout exists | Before v0.6 | First at v0.1's exit, or v0.2's if the JP layout comes later; again before v0.6 |
| Compatibility matrix (ARCH §12.4) | Rows from v0.1 | v0.6 | From v0.1 on the rows ARCH §12.4 lists for v0.1 (every build, the unknown one included; every load path, double load included; ERSC through the player's me3, Reforged, Proton, the Steam overlay and another DInput-hooking overlay for the present hook, GraceUI's since its G15; ARCH §12.4's GraceUI rows that need no input; SDR and HDR for the banner and debug view); the input-leak axis from v0.2; labels × HDR from v0.4; the full matrix certifies v0.6 |
| Release checklist (NPC §12.4) | Kalé v0.2; cards v0.4; the other five v0.5; the roster's bios from v0.5, batch by batch, every base-game bio by the v1.0 release candidate | v0.5 and v1.0 by implication | Per persona and card at the increment that first ships it to testers |

**Harness and CI** (ARCH §12.1, §12.3)

| Item | Ships | Was | Runs and gates from |
|---|---|---|---|
| `eldennet-engine eval` | v0.2 | "Eval in CI" at v0.5 | v0.2: on a change to a persona's content, the world files (`world/stages.toml`, `world/tracks.toml`, `regions.toml`), the flag catalogue (`flags/catalog.toml`, an alias's `verified` included), the KB (`knowledge/`), the lexicon (`lexicon/`), a prompt, the sanitizer or a model default, and on release tags; never on every commit. The memory set from v0.3 |
| CI `eval` stage | — | Missing | Added at v0.2, with those triggers; the provider key is a CI secret |
| `replay`, `golden check` and `update`, `probe-exe`, `fmg-import`, `flag-verify` | v0.1 | `fmg-import` and `flag-verify` at v0.2 | v0.1 (`fmg-import` for S2, `flag-verify` for S6's core flags) |
| `mockllm`, `render-prompt`, `identity-fill`, `selftest` | v0.2 | `selftest` at v0.6; `identity-fill` at v0.5 | v0.2 |
| `roster-scan`, `roster-draft`, `roster-verify` (§7.8) | Now that O46 is decided (2026-11-16); `roster-verify` with the first captures (from v0.4, once the census has run) | — | From the first roster batch |
| `bake-pools` | v0.4 | v0.4 | v0.4 |
| CI stages `fmt` to `build-release`, except `eval` | v0.1 | Implicit | v0.1, gating every merge |
| `sign` | v0.1 | Release tags only | Every tester build from v0.1 (minisign); Authenticode when a certificate exists |

---

## 17. Risks and mitigations

| # | Risk | L / I | Mitigation |
|---|---|---|---|
| K1 | A patch moves layouts, and a misread passes the self-tests | H / H | Gate first, invariant self-tests plus per-read plausibility, per-tick vtable compares, breakers, data-only updates, earlier profiles kept |
| K2 | Scans fail without Arxan neutralisation (S0-A) | M / H | Readiness wait, retries, data-side discovery (DLRF, RTTI, `.data` statics), per-group degradation. If S0-A fails outright, the owner chooses between (a) a reduced feature set built only from items that resolve on an untouched image, and (b) holding v1 until a hook-free, patch-free path is found. Never our own neutralisation, and never a dependency on a loader's Arxan option (§3.5) |
| K3 | Abort-class crash in process | L / Crit | R1–R16; no ML in process; `CoreTransport` seam |
| K4 | Antivirus flags the injecting launcher; malware lures | M / M | Signed open-source builds *(since 2026-12-27, O276: unsigned, each file with its version details and checksum)*, one canonical page, the me3-native alternative |
| K5 | Awkward Proton launch | M / M | S0-C settles a recipe for our own launcher. Until it passes, Proton players can only use a loader they already run (for example their own me3 profile). That is compatibility, not a dependency: nothing in EldenNet relies on it |
| K6 | Licence and community stance | H / M | No dependency on fromsoftware-rs or me3; no presence in their spaces; licence CI; AI disclosure |
| K7 | Unreliable talk observer or combat heuristic | M / M | Fail-closed rules, confidence thresholds, S3 and S7; persona own-initiative lines and boss-fight lines stay held until S3 passes |
| K8 | Typing gets the player killed | M / M | Gating, interrupts, hard input-release rules |
| K9 | Overhauls change identities | M / M | Identity-pack check, exact keys, fallback card |
| K10 | Spoilers and lore drift | H / M | Grounding from the playthrough state in every prompt and background job (O86), verified-only unlocks, authored text reviewed when written, test questions per character, eval |
| K11 | Tone misses | M / H | X1 in week 1, tone kit, per-persona eval gate |
| K12 | Latency, free-tier caps, outages | H / M | Seeds, pools, expiry, fallback, local presets, honest toasts |
| K13 | Hook and overlay conflicts | M / M | One MinHook, GraceUI's, chained, installed once; EldenNet hooks nothing (R12); published hook list; GraceUI's install-time warning for another overlay (GraceUI D86); compat matrix |
| K14 | Content workload | H / H | 6 personas, 6 cards and about 134 bios (§7.8): drafts from our own notes, review, lint, batches; see K29 |
| K15 | Memory pollution | M / L | Claims stay claims; bounded disposition |
| K16 | GPU contention on local setups | M / M | Background jobs at rest; cloud suggested under 12 GB |
| K17 | A modded-offline save taken online | L / H | Backups; warnings; EldenNet never writes the save |
| K18 | A flag means something other than its lead (310 not the star; 9116 not the ash) | M / M | Strict mode hides the line until S6 verifies it; conjunction guards (`star_fallen` needs `general_fallen`); data-only fixes (MEM §12.4) |
| K19 | NPCs recite the news like a fact sheet | M / M | ≤ 4 news lines; item 9; topic mode; reaction cues only, one cue line per reply, and the news cooldown per persona and item (60 s by default, so an item may return within a conversation; O28, O30, O31); C14's cued and uncued raise rates and its human sample |
| K20 | A persona's road contradicts the news (still waiting for a fight that is over) | M / M | `awaits` with a bridging stage (lint W10); stale-safe wording; C14's contradiction probes |
| K21 | Chatter: NPCs talk too much or over each other | M / M | Pacing at defaults; the heard-line TTL below the answer cooldown; `chatter.scn` and `busy_fight.scn`; X2 extended to exchanges |
| K22 | Positive grounding leaks what the model knows of the game | M / H | Test questions per character on the model's own knowledge (C9: 0 leaks over 6 per persona and 4 per roster bio), asked in X1 on every candidate model (NPC §12.2); a model that leaks is replaced, or a later decision switches on a light check (O86; §10.4; MEM §7) |
| K23 | Status or sleep misread (a wrong status word, a sleeper who talks) | M / M | S8 per status, fail closed, the `status` group's own breaker |
| K24 | Own-initiative cost or contention | L / M | The reservation rule (≤ 240 calls an hour at defaults), requests that yield to the player, autonomy off on free presets |
| K25 | A player's own profile text steers lines off tone, towards spoilers or into unsafe text | M / M | Output guards unchanged (sanitizer, banned and safety words, the contract); a player's text never unlocks a stage or a revealed entry, which only verified flags do (O86); `instructions` ≤ 35 words, no template syntax; the editor shows every warning; the safety lexicon blocks a save |
| K26 | A binding names the wrong NPC (an overhaul swaps rows; one bar id serves several encounters) | M / M | Verified keys only, with name-id agreement; a bar binding holds only while its bar shows; a mismatch disables that binding; S1, S2 and the boss-bar self-tests; release lint |
| K27 | The player's profile text leaks into a report, a log or a committed recording | L / M | No text in logs; the bundle carries counts only and scrubs an included recording; the canary scan from v0.6; lint rejects committed recordings holding profile or draft text |
| K28 | The player's profiles look broken because most kinds wait for S3 | H / L | The editor names the reason; per-kind records are data and grow with content updates; the boss-fight rule cannot be waived, because lines over scripted ones are what O42 forbids |
| K29 | The roster misses v1.0: about 170 h of authoring and capture, the captures made during a normal playthrough (no prepared saves, O58 as amended), after the roster's tools and our own engine (O84; O46 decided 2026-11-16) | H / H | Tools and lints built now that O46 is decided; batches by region and hub; drafts from our own notes; short silent bios; captures from v0.4, once the census has run; a bio ships held rather than holding the release; the DLC in v1.1; the game's data researched and documented ahead of the tools (O54; §7.8) |
| K30 | A stage-independent bio goes stale once the NPC's story changes it (a later form, a turn to hostility) | M / M | Every form binds the same id, and hostile or bar-holding forms speak combat lines only by rules (a) and (b); the bio holds first-meeting facts; `knows_when` for the land; a stage track once S6 verifies the NPC's block |
| K31 | A generated bio carries a paraphrase of game text or a lore error | M / M | Drafts read only our own notes; a person edits every field; `kb-draft --check` (≥ 6 words); the second reader; PL10–PL12 |
| K32 | Our own engine's design changes memory, prompts or context after work is done | M / M | Principles only until it is designed (O84; roadmap S8.1); the GAL, Augur, identity, spoiler layers and pacing do not depend on it; one bio structure (O46) for its context assembly to map |
| K33 | The roster's named bosses spoil, since it is shown from the start | M / M | First-meeting text only, the seen fields alone for a boss the game never shows calm, the Stranger Test at the opening state when each bio is written (§7.8), names from the player's install, name order with no region or order of play (GraceUI D67) |
| K34 | Memories of other NPCs pollute journals or carry spoilers | M / L | A heard line spreads no news (O34); the memory job reads only grounded inputs (O86); each witness writes its own memory, deduplicated by event id (§10.3); `said` and `seen` kept apart; caps; recall designed with our own engine (§7.8) |
| K35 | The lived layer drifts an NPC away from its bio (a change of voice, aims or ties that no memory supports) | M / M | It changes only what cited memories justify: identity rarely, aims and ties moderately, voice only after a sustained pattern; grounded inputs only; per journey, never in a shipped file (§7.8; MEM §13.3, §13.5, §13.7) |

---

## 18. Decision log

| Decision | Choice | Alternatives | Why | Source |
|---|---|---|---|---|
| Process model | One DLL plus a launcher, which since O71 stays in the background while the game runs as the crash watcher; from code plugins on, the plugin hosts outside the game (O70) | P2 split brain; sidecar server; a short-lived launcher (the first reading) | Fewest parts. The split does not isolate game reads and adds antivirus risk; only something outside the game can record its crash (O71) | ER06 §5.1; J1 #11; proposal 0001 §13.7 |
| Language | C++20 for the DLL, the launcher, our own engine and the tools that link it; the Windows binaries built on Linux CI with clang-cl and lld-link against the MSVC CRT and Windows SDK that xwin downloads (pinned), and a MinGW-w64 build whose tests run under Wine; Python for the repository's own tools | Rust, this design's language until 2026-11-16 | Owner decision (O60). Rust was chosen for fromsoftware-rs and hudhook (ER02), and O48 ruled out fromsoftware-rs; SkyrimNet, EldenNet's foundation (O53), is C++, and so is our own engine on its logic (O84) | O60, O84; WHY§102 |
| Loading | Own launcher; loader-agnostic DLL; me3-native compatible | me3 profile; proxy DLLs | Owner decision; proxies conflict and cannot carry ERSC | ER02 §2.1, §3.3 |
| Game access | Own GAL behind `GameBackend` / `SysLayer` | Vendored fromsoftware-rs | Owner decision; single-build panics; licence | ER02 §4.1; J1 §7.1 |
| Memory discipline | Reads only; no calls after registration; SEH-guarded copies | A C++ catch-all only; page checks | Access violations escape a C++ `catch (...)` | P1 §2.8; J2 G2 |
| Arxan | No neutralisation; S0-A blocks | dearxan | No code patching; scans must be proven | ER02 §5; J1 claim 6 |
| Version gate | PE version, region, product, timestamp; unknown → L1 | Probation mode | No silent misreads | J1 §7.1 #8 |
| Ladder | Off, L1–L4, Dormant; no flags → chat off | — | Spoiler safety over availability | P3 §2.5 |
| Cadence | One time-based 4 Hz task | Frame-counted | Robust to frame rate | J2 G21 |
| Event engine | Augur: data rules, pure core, ordered bus, golden tests | Hard-coded tables; threaded bus | Owner decision; determinism | J2 §2 #5; J1 §7.5 |
| Confidence | Per rule or branch; consumers threshold | None | #771 | J3 #15 |
| Tiers | Persona (a bio with a verified stage track) / character profile (a bio: every other named NPC and named boss) / card / mute default | Persona / card / mute default (before O43's update); a voice for named NPCs without a profile | The owner chose to curate every named NPC and named boss (O43, updated 2026-11-07); default-silent still covers everyone without a profile | O43, O45, O46; §7.8 |
| Identity | Curated keys; runtime names; stage identity line; pack check | Name keys | Forked memories; reveals | ER04 §7; J3 #19 |
| Typing safety | Gating, no freeze | Freeze | Freeze is single-source and untested from a task | ER05 §11 |
| Mouse in chat | DInput/XInput only | Game predicate hook (P3) | Owner rule; one build only | J1 #14 |
| Prompt | 11 cache-ordered blocks plus block 5b (§10.6), original text | — | Caching, recap, freshness | SN02 §4 |
| Pacing | Whole pages, reading time | Typewriter | Genre and cadence | J3 #2 |
| Commit | On display | On generation | #548 | SN00 §3 |
| Bark floor | Seeds + pools for every combat and idle line, fighting personas' included; live only for call-outs, autonomy ticks and calm persona lines | Pools only; live combat lines | Silent first fights on free and local tiers; a combat line is worth showing only within 1.2–3 s | J3 #7–8; O37, O42 |
| Pool keys | Combat context-free; idle by region, time, weather | Unkeyed | Wrong time or place in lines | J3 §7 #6 |
| Ambient | Kept, sparse | Deferred (J2) | Requirement 3 names the environment | J3 #9 |
| Memory | Journal + keepsakes whole; facts; claims; each witness writes its own memory of a scene, deduplicated by event id; a lived layer per journey (O46) | FTS notes; summary only; embeddings; one memory per scene, or one per linked identity | No recall tuning; callbacks survive; each NPC keeps its own view, and SkyrimNet's duplicates from linked identities are avoided (WHY§99) | ER06 §5.4; J2 G9; WHY§98, WHY§99 |
| Claims | Code-validated basis; `check_key`; ±1 disposition | — | Injection-resistant | P1 §5.9 |
| Spoilers | Grounding alone: the playthrough state in every prompt and background job; verified unlocks; authored text reviewed when written; a character's name kept out of its own prompt fields until the game shows it; a few test questions per character on the model's own knowledge; strict only | Strictness setting; forbid lists in the prompt; the guards kept beside grounding until O86 (locked-term sets, an output lock, tells, reveal lists, a fallback ladder); a per-line check for major-twist words | Owner decision (O86): what our prompts hold is safe by construction, and what remains is the model's own knowledge of the game, which test questions measure and model choice answers | J3 #20–21; O36, O86 |
| World awareness | Derived world stages and tracks; a pure per-persona `known(P)`; block 5b in cache B | KB `always` entries only; one ordered world phase; software latches | The KB's always slots were full and per persona; demigods fall in many orders; outcome flags already latch in the save | §10.6; MEM §12; owner requirement 2026-11-06 |
| News timing | Known at the next flag frame | Rumours that lag by play time per region | The owner asked that NPCs be aware; deterministic and rollback-free; vanilla NPCs also react at the next talk | MEM §12.5 |
| Claims and knowledge | `slew:<boss>` proved only when the persona knows the boss's fall | Proved by the flag alone | No NPC vouches for news it could not have heard | MEM §2.5, §12.7 |
| Claim proof and certainty | Knowing the boss's fall at any certainty, hearsay included, proves a `slew:<boss>` claim | Fact certainty only; a third header for claims that fit hearsay | The promoted group says only that the Tarnished's word fits what the persona holds; the persona weighs hearsay by its own character; the no-doer rule governs world lines, not the Tarnished's own claims; a stricter rule would rewrite the verified MEM §2.8 worked example for no gain in v1 | MEM §2.5, §2.8, §12.7 |
| Shared news | None in v1: news reaches a profiled NPC only by its own paths in `known()`; an NPC-to-NPC exchange may leave a memory of the other NPC, never a world fact | Circles of acquaintance that pass news among NPCs | O34's rule that a heard line spreads no news keeps spoiler control exact; with the roster, circles become worth having, and their design waits for our own engine's (§7.8) | §1.2; MEM §12.5; O34, O45 |
| Lore in roads and news | A road, tie line or `heard` line states only what its flags or the persona's own vanilla stage show, or lore in a played-observation record (`basis = "played"` with `evidence`); a `played` tie without evidence is inert, and release lint rejects it | A general-knowledge mark on a tie that lowers or hides lines | GK is LIKELY at best (ER07 §5), and content may be no more certain than the research: strict mode applied to lore | NPC §3.6; MEM §12.2, §12.10 W8 |
| How late the world is tracked | Nine world stages, up to the capital buried in ash (three reach none of the stages authored so far, until Boc's later stages bring two of them to him, MEM §12.4); each stays silent until S6 verifies its flags | Early-game stages only; an owner question | Strict mode keeps an unverified late stage silent, so tracking late costs no safety | §10.6; MEM §12.4, §12.8 |
| Event clears | A lint-only `clears` list on a world stage names the persona flags the event may clear; W10 checks every bridging stage against it at the fixture state after the event | Trust a persona flag to stay set after the event | TGA's Radahn group writes Alexander +8 and Blaidd +13 false, which is only a hint about the game (ER07 §2.4); no bridging stage may depend on such a flag until S6 records what the game does | MEM §12.2, §12.10 W10 |
| Saves | No redirection; launcher backups | Redirect hook; file swap | Fewest hooks; no writes | J1 #27 |
| Offline | Own gate incl. set count; anti-cheat check; no online-property write | me3 `start_online` | Owner decision | ER05 §3; J1 #26 |
| Title-screen gate | Clean at the title with lobby `None`, no anti-cheat and `session` healthy; network for the wizard and silent self-test only | Gate false at the title (no wizard self-test) | No multiplayer session exists before a world loads; speech stays dormant | ARCH §5.1; review |
| Sheltered context | The Roundtable (SpEffect 9621) and resting at a grace (flag 9000, once S6 verifies it) waive the two hostile-distance checks, never the boss and combat checks; nearest-persona reach 8 m | No waiver; waive every check | Chat in safe places without weakening the combat and boss checks | §8.1; NPC §5.4; review |
| Self-test placement | Image checks before registration; game-object tests on the first ticks; failure → inert task | All tests before registration | R1 forbids game-object reads outside the task | ARCH §3.2; review |
| Text | Hook-free FMG table walk | `GetMessage` call or hook | Reforged hooks it; no calls | ER01 §8.3 |
| LLM | One OpenAI-compatible client, 7 slots (`draft` serves the profile helper, §7.7; `decisions` the decision calls, §11.2), each with a provider of its own, and `actions` and `vision` reserved (O88); a retry that never drops the reasoning switch, a backup request, a quantisation floor and a budget of requests per hour (§11.1); *2026-11-21, O96:* a provider's `api_style`, chat or System One, read by decision calls alone | Several SDKs; a retry without the optional body, reasoning switch and all (SkyrimNet 1.2.0) | Industry convergence; a reasoning model whose switch is dropped may spend its whole budget thinking (WHY§98) | ER06 §5.2; WHY§98 |
| Decision calls | Our own format over chat completions: code builds the legal options and the model picks one (an enum schema where supported, else a plain answer read by meaning; plain yes or no questions; logprobs where offered, no hard confidence cut-off; thinking off by default; a rules fallback always); in v1 the next speaker at a shared place, silence always offered, its addressee set by code; later the recall gate. *2026-11-21:* on a provider set to it, System One's typed question, with a chat-format retry on the fallback model and the rules behind it (O96); the next speaker picked with its addressee, as pairs code builds, and whom the player's line addresses when two or more may answer (O97) | Typed decisions with a 0.70 confidence cut-off; the reserved `meta` slot and `DecisionRequest`; no decisions in v1 | Code gathering the records a question needs reached 93–100%, against 0–25% for a model handed an index; chat read by meaning matched or beat typed decisions, whose cut-off lost about a quarter of right answers (WHY§99, LIKELY); a classifier answers in a fraction of a second with probabilities, on the key the default preset already uses (O96) | §9.7, §11.2; ARCH §11.8; WHY§98, WHY§99, WHY§280; O96, O97 |
| Templates | The template engine fails loudly on unknown names, keeps null and missing apart, has real booleans, a real substring test and built-ins safe on empty strings; the function reference and the lint's allowlist come from one registry; records enter prompts as quoted data | Stock template behaviour | Unresolved variables reached SkyrimNet's model 12 times in the captures, and instructions planted in records were obeyed (WHY§99, LIKELY) | §8.3; NPC §7.1; WHY§99 |
| Generic address | One-line, distance-gated call-out (v0.6) | Multi-turn; taunt key | "Simple things"; no typing near foes | J1 #18; J2 #10 |
| Content size | 6 personas, 6 cards + fallback, and a bio for every named NPC and named boss of the base game: about 140 named profiles, the six personas included (§7.8) | 6 personas and 6 cards only (before O43's update); the DLC's roster in v1.0 | Owner decision (O43, updated); drafts from our own notes make the roster affordable, and review keeps it ours; the DLC waits for its research and saves (O46) | O43, O46; J2 §5 |
| Order | Chat before barks; X1 in week 1 | Barks first | Core value early | J2 G18 |
| Overlay library | Dear ImGui 1.93.0 with its own DX12 and Win32 backends, hooked with MinHook 1.3.4, both pinned, since 2026-11-16 in place of hudhook 0.9.3; GraceUI's `grace-host` holds them since GraceUI's G15 (2026-11-08) and never unhooks or unloads while the game runs, and EldenNet draws through GraceUI, its F11 view on Dear ImGui's core with no backend | hudhook 0.9.3 (Rust; the choice from 2026-11-06 until the re-base on C++); kiero plus our own MinHook; our own DX12 hooks | Owner decision (O25, as changed on 2026-11-16). Dear ImGui MIT, MinHook BSD-2 with its Hacker Disassembler Engine (BSD-2), no AI clause (checked 2026-11-16); one copy of each library in the process (R12) | ER02 §7.1; ARCH §12.1; GraceUI §2.9 |
| EldenNet's own hooks | One hook library of EldenNet's, in `en-gal` behind `hooks`, for game functions and system functions GraceUI does not hook; each hook installed once after GraceUI's, never removed, and approved with its spike | A hook service in GraceUI; never hooking | Owner decision (O65): the evidence rules out two libraries on one function, not one library per process (WHY§86) | ER02 §7.1; proposal 0001 §3 |
| Plugins | Content plugins (data only) from 1.1, checked like EldenNet's own content and loaded between the shipped content and the overrides; code plugins through a published C interface after v1.0, each turned on once by the player, its rules set now (§13); no hook service for plugins at first | The overrides only; code plugins in v1.0 | Owner decisions (O66, O68, O69): content can be shared without the risk of code now, and other mods can build on EldenNet later | Proposal 0001 §4–§8; WHY§87 |
| Plugin installation | The Plugins folder (a folder or a `.zip`) installed by the launcher before the game starts, and the dashboard's drop zone, this PC only; one installer and one set of checks; code never through the browser | The folder only; the dashboard only | Owner decision (O67) | Proposal 0001 §6 |
| Plugin manifest | `plugin.toml`: id, name, version, kind, EldenNet range, author, licence, summary, and every file with its size and SHA-256; only listed files are read | No manifest | A plugin must say what it is and what it holds, and a half-copied one must be caught | Proposal 0001 §5.2 |
| Plugin content | Profiles, cards and lore may be added or replaced whole, and fields layered onto shipped profiles; never identity, flags, world stages, the lexicon, event rules, prompts or game layouts; game facts only from EldenNet's verified data | Plugins replacing anything | Game facts are verified by EldenNet (O48), and the playthrough state that grounds every prompt must stay whole (O86) | Proposal 0001 §5.1, §5.4 |
| Plugin archives | `.zip` only, stored or deflated, ≤ 32 MiB and 2,000 entries, ≤ 128 MiB unpacked (EST); no path outside the plugin's folder, no links, no names that differ only in case; a content plugin holds only `.toml` and `.md`; nothing runs while it is checked | Any archive format | A crafted archive is the obvious attack on an installer | Proposal 0001 §6.3 |
| Plugins' model calls | Within EldenNet's pacing, budget and gates, each shown on AI › Requests with the plugin's name | A budget of their own | The player pays for every call and must see whose it is | Proposal 0001 §7.1 |
| Where code plugins run | Outside the game: one plugin cluster, a plugin host process EldenNet starts once it has reached Ready, for every row set to Cluster; a host of its own for a row set to Detached; a separate link per plugin; inside the game only for a plugin that must draw in game or patch the game, after a stronger warning | Inside the game (O68's first reading); one process per plugin | Owner decision (O70): a plugin crash stops plugins, never the game or EldenNet, and a crowd of processes is avoided | Proposal 0001 §13.3 |
| Plugin validators and safeguards | Nothing installs until its validator passes, checked in `plugins\pending\` and moved into place whole; content dry-run at the fixture states; code checked statically, by the library-clash check against every installed plugin (on or off) and by a trial run; a breaker per content plugin, budgets and a watchdog per code plugin, quarantine after two stops; the plugins-stopped pop-up with four choices | A validator alone | Owner decision (O70): no check before can foresee every fault, so faults are caught while running too | Proposal 0001 §13.1, §13.2, §13.5, §13.6 |
| Unprompted news | A reaction cue computed by the conversation subscriber: three reactions (own stake, the Tarnished's part, local talk) chosen by the persona's `awareness.news` (O30, decided 2026-11-07); at most one cue line per reply, on a reply or on the persona's own greeting; repetition by the `news` cooldown (60 s per persona and item by default); the model decides | News only when asked; a cue for every new item; a seeded roll; Augur rules over world state; a separate rule file of reactions; freshness dated from flag edges; once-only records (before O31); a 3 h cooldown (before O30's decision) | Owner decisions O28, O30 and O31: a reaction, never every time, no count limit, three reactions by temperament and a 60 s cooldown. Every reaction reads an exact record; W1 keeps world state out of Augur; nothing has to date a world change | O28, O30, O31; MEM §12.13 |
| Test schedule | Every check runs from the increment its subject ships in; deterministic, measured and zero-tolerance checks gate there; judged rates gate there once the judge check passes; costly sweeps cover each increment's additions and certify the release candidate | C14 reported only; gated from v0.5; reported at v0.5 and gated at v1.0 (the earlier recommendation) | Owner decision (O29): "test everything asap that makes sense"; no increment ships a feature that is neither gated nor measured | O29; §14, §16.3 |
| Unprompted speech | One model: every own-initiative line has a motive; each motive is an event type with a player setting and a cooldown; allowances say who may act on it; one scheduler admits every line | A separate mechanism and limit per feature | Owner decisions O31 and O39; one rule set, one replay harness, one settings page | O31, O39; §9.4 |
| Line pacing | A gap (2.5 s any two lines; 8 s within a fighting group), a window per class (6 fight, 2 idle, 4 talk per 60 s) and a cooldown per event type keyed by scope; replies exempt; live calls reserve a window slot | Probabilities; once-per limits; one window for every class; a chain depth | Owner decision O31; deterministic; readable in a busy fight; bounds model calls without a count | O31; §9.4; NPC §9.4 |
| Reaction settings | `settings.toml` schema 2: `[reactions]` on and cooldown per type; the `pacing`, `range` and `autonomy` inline tables; `features.npc_to_npc`, `self_awareness` and `status_awareness`; keys ship with each feature, their rows on the menu's Behaviour pages (PAGES §4.5); the safety and spoiler layers and the context gates are not settable | Feature switches and bark density only; a spoiler setting | Owner decision O33 | O33; ARCH §11.5, §11.6; NPC §9.1 |
| Speaking up | A pure motive from recorded state (`beckon` verified by S6; `StageChanged` and `NativeTalkEnded` with a 10 s settle window, or the game's played flag); one live line with a seed fallback; fail closed before S3 and on unknown consciousness | Greet on every approach; flags alone; let the model decide | Owner decision O32; read-only; nothing invented; never over a native line | O32; §8.9; MEM §12.14 |
| Autonomy | A per-NPC timer (120 s); an autonomy call on a tick only when pacing would admit a line (the tick itself runs whatever `autonomy.enabled` says, and `stage_talk` uses it too); a call reserves its slot, silence included; each call offers one of the speaker's `subjects`, by a pure rotation | A timer alone; a director that picks speakers (a later seam, §13); news and reactions only | Owner decision O37, and the owner's word that autonomy may turn to what an NPC likes (O30); calls stay within the talk window (≤ 240 an hour at the defaults); the rotation replays bit for bit | O37, O30; §9.8 |
| NPC-to-NPC | Lines are audience-tagged events; the addressee or the nearest listener on the speaker's side (either side in a fight) answers; a heard line lives 6 s, under the 20 s answer cooldown; generics answer from pools keyed to the line, personas live outside fights; no news spreads | A chain depth; a speaker selector for answers that may pick no one (the next own-initiative speaker at a shared place is a decision call, §9.7, which since O97 picks its addressee with it); shared news | Owner decisions O34 and O39; exchanges end by pacing alone | O34, O39; NPC §9.8 |
| Self-awareness | A persona's own lines in its prompt and memory; a generic's ring of its own lines; a "you, now" line; native lines through `NativeLineHeard` after S10 | History only | Owner decision O35; the ring already exists for variety | O35; MEM §1.4 |
| Spoiler prompting | Positive grounding: block 5b in three parts and items 4 and 9 set out the present; `forbid` eval-only, the topics of each character's test questions; no filter on output (O86) | Forbid lists in the prompt; a spoiler setting; tells on output, C9's judged part and a three-step fallback (kept beside grounding until O86) | Owner decisions O36 and O86; forbid lists prime small models (J3 #10); what a prompt holds is safe by construction | O36, O86; MEM §7 |
| NPC types | Our own `identity/types.toml` of kinds, types and tags from GAL signals; a slot per persona and per seen named NPC; allowances only narrow | Per-NPC settings only; types from runtime names | Owner decision O38; labels in our words keep the page spoiler-safe | O38; §7.6 |
| Profiles | Three depths of one system: the archetype card as the kind profile, a character profile for one NPC, the persona; each carries `subjects` and optional `instructions`; a character may build on a card (`base`), and the player's layer goes on top | Per-NPC instructions only; whole-file overrides only; a card per boss | The owner asked to instruct each NPC, bosses included (O43); one schema family, one loader and one lint set; a boss needs one character's facts, not a kind's | O43; §7.7; NPC §4.5 |
| Bindings | An NpcParam row with its name id, a non-zero entity id, or a live boss bar's name id; each a lead until S1, S2 or a sighting in the player's own game verifies it; nothing speaks on an unverified binding | Talk codes as keys; runtime names; a bar id valid outside its fight | The GAL reads no per-character talk code and the datasets disagree (NPC §2); names fork memories; a bar id is authored per encounter (ER05), so it binds only while its bar shows | O43; §7.2, §7.7 |
| The player's profiles | `%APPDATA%\EldenNet\profiles\`: a layer per slot (instructions, subjects, register, reply length), character profiles of their own and an optional bio of the Tarnished (its seen fields only); each file validated alone by the watcher; lexicon and wording lints warn and no spoiler check applies, while schema, caps, predicates, template syntax and the safety lexicon block; output guards unchanged; never bundled or uploaded | Whole-file overrides only; profiles in `settings.toml`; edits to shipped files | A layer survives content updates; one file per slot resets cleanly; the player's text is theirs, only verified flags unlock a stage or a revealed entry (O86), and the guards on output keep safety where it was | O43, O46, O86; §7.7; ARCH §11.6 |
| Profile drafting | On the player's click only, one `draft` call turns the player's own notes into a draft of the editable fields, shown for review and saved only by the player; it reads no game text, no name the notes or the player's own text do not give and no shipped private field; ≤ 20 a session | No helper; runtime bio generation; profiles the model updates over time | Our proposal within O43, to make the owner's per-NPC instructions easy to write; it goes beyond SN00 row 16's offline-only drafting by running in game, but only on the player's click, from the player's own notes and text (never game text), and only as a draft the player reviews and saves; row 17's self-updating bios stay dropped: no model changes a profile by itself | O43; §7.7; NPC §4.7 |
| Roster drafting | `eldennet-engine roster-draft`, offline on the author's machine: one call per NPC turns our own research note into a draft bio; a person edits every field, a second reader does the spoiler review, the lints and the ≥ 6-word overlap check run; no game text, export or vanilla line reaches the model | Hand-writing every bio (MEM §5.6 before O45); runtime generation; drafts from the NPC's own lines (SN00 row 16) | The owner's "we will generate a profile for them" (O45) at about 140 bios; our own notes as the only input keep game text out; review keeps quality and spoilers where hand-writing had them | O45; §7.8; MEM §5.6 |
| Character bio | Five layers: the first meeting (seen, self, voice, speaking up, knows), later truths revealed by verified stages, companion, lived per journey, and the Tarnished's own; about 450–550 words of first-meeting prose for an NPC that speaks; a secret never in the first meeting, a liar's cover story in its `claims` | O46's draft (no claims, aims or ties, no companion or lived layer); SkyrimNet's ten parts, secrets included | Owner decision (O46, as revised in proposal 0004): models leak and Elden Ring is built on mystery, so an NPC holds only what is safe to hear now; skills matter only beside the Tarnished | O46; proposal 0004; WHY§96, WHY§98 |
| Followers | After v1.0, when actions open, on the companion layer every bio carries from v1.0 and the game's own summons use first | Designed now for a v1 release; summons only | Owner decision (O85): following needs actions, which are later-version seams | O85; §13 |
| Free conversation | Every NPC with a profile (personas, the roster's bios and the player's own character profiles) converses when conversable and keeps memories of the Tarnished and of other NPCs; the predicates, built-in rules (a) and (b), gates, pacing and spoiler layers are unchanged | Conversation and memory for personas only (O43 before O45) | Owner decision O45; one rule for every profile, whoever wrote it (the player's own included: our reading of O45) | O45; §7.8 |
| Speaker data | The speaker's handle resolves through verified keys to one profile id, which keys its bio, stage track, allowance slot, journal, facts, claims, lived layer, world record, cooldowns, seeds and pools | Runtime names; a key per store | The owner's "match it by ID" (O45); names fork memories and leak reveals ("Identity" above) | O45; §7.2, §7.8 |
| Grounding without a stage track | Its bio (the first meeting, `knows_when` once verified, the companion layer when summoned, the lived layer), its memories, the land by `known(C)` over the sky, its home and where it stands now, the here and now, and its own story's stage only once a stage track exists for it | Story facts written into bios; a line that it knows nothing | Grounding from the playthrough state (O36, O86) with nothing it has not reached; a stage needs S6 | O36, O45, O86; MEM §12.5 |
| Waiting for our own engine | Memories of other NPCs (caps, recall), exchange-triggered memory jobs, context and prompt assembly for a non-persona conversation, the voice layers: principles now, designed with the engine; settled for it already: one memory per witness, recall gathered by code, the client's lessons, decision calls and the template engine's rules (§7.8, §8.3, §10, §11) | Designing them all now; Min's DLL | The owner chose an engine of our own on SkyrimNet's logic (O84); Augur, the GAL, identity, the spoiler layers and pacing do not depend on it | O45, O84; §7.8 |
| Generic calm lines | Every calm line of a card or a character profile waits for S8's sleep or senseless signal for its kind | Idle remarks without the check; generics treated as awake until S8 | Owner decision O44: a sleeper never talks | O44; §8.9, §9.4 |
| Status effects | Seven statuses of our own as event types from S8's classification; own and witnessed; spoken reactions only; fail closed; sleep feeds "conscious" | HP wording only; build-up events first | Owner decisions O40 and O41 | O40, O41; §9.9 |
| Combat dialogue | Every combatant; NPC pairs engage by hits once S7 verifies `last_hit_by` for NPC attackers (and by distance once it verifies the team-pair table); persona combat lines seeded and pooled; boss-fight lines on by default, per kind as S3's scripted-line detector passes | Generic barks against the Tarnished only; boss-fight lines off | Owner decision O42 | O42; §9.2, §9.10 |
| Stance and concealment | A stance per viewer (`enemy`, `ally`, `turned`, `bystander`); an attack with no source within 20 m marked unseen; a concealed Tarnished neither greeted nor addressed; each read verified in game first | "Not hostile" alone; naming any attacker; greeting a hidden Tarnished | A charmed foe or a summon is more than "not hostile"; SkyrimNet 1.2.0 showed both where our design had neither (WHY§98) | §6.5; ARCH §8; WHY§98 |
| Actions | None in v1; action and gesture allowances shown as seams | Gestures only; full actions | Owner decision O41; R2 | O41; §13 |

---

## 19. Decisions for the project owner

**Status: O1–O29 and O47–O51 decided by the owner on 2026-11-06, O30–O45 and O53 on 2026-11-07 (O52 the same day,
since superseded), O54–O57, O59 and O60 on 2026-11-08, O61–O63 on 2026-11-09, O58, O64, O65–O72 (proposal 0001,
plugins) and O73–O79 (in-game data, the devkit, EldenNet off game; proposal 0002) on 2026-11-15; O80–O83 (proposal
0003) put and withdrawn, and O84 (our own engine) decided, on 2026-11-15; O86 (spoilers by grounding alone) decided the
same day; O46 (proposal 0004), O85, O87 and O88 on 2026-11-16, and O25 changed that day (the overlay, for
C++), and O89–O91 (the plan for the first in-game build) the same day, and O92 (R1's naming route) on 2026-11-17, and O93 (EldenNet's text at GraceUI's larger default size) on 2026-11-20, and O94 (the talk key, one key) and O95 (the first pages' choices), O96 (System One for decisions) and O97 (decisions choose the addressee) on
2026-11-21, and O98 (a home-network model server) and O99 (the fifth pages slice's readings) the same day. O100 (EldenNet's own address library, built by the Lodestar session) the same day. O101 to O103 (Lodestar's proposal 0005) the same day, as recommended, and O104 (the fourth pages slice's readings). O105 (the fourth read-only round's wide search) on 2026-11-22, as recommended, and O106 (retire R1), O107 (the lint's slurs kept hashed) and O108 (a banner and the open chat box) the same day. O109 (three questions on the pilot Kalé) on 2026-11-23, as recommended, and O110 (the chat toast's and the speaking levels' words) the same day, and O111 (the owner's game files as research inputs). O112 (the profile editor's words as written, its save on the PC only, its release in v0.2), O113 (the chat box takes the keyboard, never the mouse) and O114 (plain words for a known build EldenNet cannot read) the same day, and O115 (errors after the game's window has closed recorded quietly). O116 (the seventeenth read-only round writes three numbers of the character) on 2026-11-24, as recommended, and O117 and O118 (the eighteenth round's reading of the near characters and its tasks) the same day. O119 (the Content packs page's readings and words) the same day, as written, and O120 (two built texts that mislead, and Writing content's own-profile section). O121 to O123 (the twentieth read-only round's reading, its level found by the numbers it writes, its tasks) and O124 (the level of the player, NPCs and enemies, a wish) the same day, and O125 (the Docs and Bug report pages' words) as built, and O126 (the read round's report up to 1 MiB, the owner's word), and O127 (AI › Requests, the Model calls card and Pause AI's words) as built. O128 (System › Performance's and Traces' words as built, and Traces' 90th percentile) on 2026-11-25, as recommended, and O129 to O133 (Workshop's words, its switch at once, its recording switch, this PC alone, and Logs' level words) the same day. O134 (EldenNet's subtitles and chat box follow GraceUI's Plain text from the next launch) and O135 (Workshop's drafted words, as built) the same day, as recommended, and O136 (a character's focus and stamina, a wish), O137 and O138 (the twenty-first round's tasks and reading), and O139 to O142 (X1's candidates, its runs on the owner's PC through LLM Jobrunner, its cap and its scoring), and O143 (runs of different risk kept apart, a read round carrying casual read-only measurements). O146 (SQLite's source: www.sqlite.org allowed, 3.54.1 pinned) and O144 (the rollback choice, asked only when what would be forgotten matters) the same day, and O145 (no speaking-up settings in v0.3) and O147 (a feature ships only in a version where it works, whole). O148 (v0.3's words, with four changes) and O149 (Grace's ten rail icons) on 2026-11-28, as recommended, and O150 (a modifier beside each key, the owner's own, postponed the same day), and O151 (the twenty-second read round, every option), and O152 (the talk key's default `V`, provisional). O154 (GraceUI's log files named to players, as drafted) on 2026-11-29, and O155 (C11's and C14's probes through Jobrunner, on the owner's servers), and O156 (icons for the rail's foot, book and cube), and O153 (the talk key's default `B`, after round 22's presses), and O157 (the twenty-third read round, a level gained and one death). O158 to O167 (v0.4's offline plan) on 2026-11-29, all as recommended. O168 (the twenty-fourth read round, two levels) the same day. O169 (C14's cued raise about a fifth, not half) the same day. O170 (a dedicated session for knowledge, the playthrough and spoilers, once proposal 0006 is decided) the same day. O171 to O180 (proposal 0006, knowledge global and personal) on 2026-11-30, all as recommended. O181 (a Recall line before every reply, in the same call) the same day. O182 (the twenty-fifth read round, with an NPC invader) on 2026-12-04, as recommended, and O183 (a call's payload, its prompt and Recall line, visible to every player: proposal 0007), and O184 to O187 (every call, no guard, both views, the whole answer) the same day.**
Every decision is recorded in full in
[docs/DECISIONS.md](../DECISIONS.md), the one record: the question as it was put, the options, what was decided, the
owner's words and what each amends or supersedes. This section is its index; each O-number the design cites is a row
here and an entry there. O47–O53 were not questions of §19: they were first recorded in CLAUDE.md, and are indexed
here like the rest. A question that comes up later is added to DECISIONS.md as a new entry marked **Open**, with a
recommended default, and as a row here, until the owner decides it; the answer is recorded in the entry with its date,
and a later decision amends an earlier one by a note, never by rewriting it. GraceUI's decisions that change EldenNet
keep their G-numbers and are listed in DECISIONS.md's last section
([GraceUI's decisions that change EldenNet](../DECISIONS.md#graceuis-decisions-that-change-eldennet)), not in this
table.

| # | Question | Decision, in brief | Status |
|---|---|---|---|
| [O1](../DECISIONS.md#o1) | Project name | Keep "EldenNet" for development; pick the public name before the v0.6 public test; on 2026-11-16 the owner kept EldenNet as the public name | Decided 2026-11-06 |
| [O2](../DECISIONS.md#o2) | Process model | Monolith | Decided 2026-11-06 |
| [O3](../DECISIONS.md#o3) | Game-access backend | (c) our own GAL | Decided 2026-11-06 |
| [O4](../DECISIONS.md#o4) | Sources for patterns and offsets | (c) own code; research facts are leads until confirmed | Decided 2026-11-06 |
| [O5](../DECISIONS.md#o5) | How EldenNet starts | Own launcher; me3-native documented; no proxy | Decided 2026-11-06 |
| [O6](../DECISIONS.md#o6) | Save separation | None in v1, with rotating backups; redirect hook spiked in v1.x | Decided 2026-11-06 |
| [O7](../DECISIONS.md#o7) | Default LLM provider | Offer both; suggest cloud under 12 GB of VRAM | Decided 2026-11-06 |
| [O8](../DECISIONS.md#o8) | TTS | v1.5 | Decided 2026-11-06; changed by O260: now, as a try-out |
| [O9](../DECISIONS.md#o9) | Typing safety | Gating only | Decided 2026-11-06 |
| [O10](../DECISIONS.md#o10) | First content pack | Six early personas, a pilot first | Decided 2026-11-06 |
| [O11](../DECISIONS.md#o11) | Gamepad support | Keyboard + Steam floating keyboard if S4 passes; intent list in v1.1 | Decided 2026-11-06 |
| [O12](../DECISIONS.md#o12) | Unknown builds | Banner only | Decided 2026-11-06 |
| [O13](../DECISIONS.md#o13) | Call-out replies | On, in v0.6 | Decided 2026-11-06 |
| [O14](../DECISIONS.md#o14) | Ambient barks | Sparse (now a pacing value, O31) | Decided 2026-11-06 |
| [O15](../DECISIONS.md#o15) | Archetype cards | Six cards plus the fallback | Decided 2026-11-06 |
| [O16](../DECISIONS.md#o16) | Language | English only | Decided 2026-11-06 |
| [O17](../DECISIONS.md#o17) | Content safety | Faithful | Decided 2026-11-06 |
| [O18](../DECISIONS.md#o18) | Player's name | After introduction, per persona | Decided 2026-11-06 |
| [O19](../DECISIONS.md#o19) | Melina, bosses, invaders | Silent in v1; since O43 and O45, anyone without a profile; Melina has ours since O63 | Decided 2026-11-06; updated 2026-11-07 |
| [O20](../DECISIONS.md#o20) | NG+ memories | Hidden | Decided 2026-11-06 |
| [O21](../DECISIONS.md#o21) | Telemetry | Local only, never uploaded | Decided 2026-11-06 |
| [O22](../DECISIONS.md#o22) | Distribution | GitHub canonical, with the AI disclosure; no Nexus mirror for now | Decided 2026-11-06; changed by the owner 2026-12-26 |
| [O23](../DECISIONS.md#o23) | Generated bark pools in v1.0 | Seeds + pools, gated by X2 | Decided 2026-11-06 |
| [O24](../DECISIONS.md#o24) | Floating bark labels in v1.0 | Feed + labels, labels once `camera` passes | Decided 2026-11-06 |
| [O25](../DECISIONS.md#o25) | Overlay library | Dear ImGui 1.93.0 (its DX12 and Win32 backends) and MinHook 1.3.4, pinned, replaced hudhook 0.9.3 on 2026-11-16, for C++; held by GraceUI's host since its G15 (2026-11-08), never unhooked or unloaded while the game runs | Decided 2026-11-06; changed 2026-11-16 |
| [O26](../DECISIONS.md#o26) | Game text in another language | (a) in v1; (b) in v1.1 if S2 confirms it | Decided 2026-11-06 |
| [O27](../DECISIONS.md#o27) | Pattern derivation log | A short note per pattern | Decided 2026-11-06 |
| [O28](../DECISIONS.md#o28) | Do personas raise new world news unprompted? | Yes, only when a recorded reaction prompts it | Decided 2026-11-06; updated 2026-11-07 |
| [O29](../DECISIONS.md#o29) | Does C14 (world awareness) gate releases? | Yes; every check runs as soon as it makes sense | Decided 2026-11-06 |
| [O30](../DECISIONS.md#o30) | Which reactions let a persona raise news unasked? | (b) three reactions by temperament; 60 s cooldown | Decided 2026-11-07 |
| [O31](../DECISIONS.md#o31) | Do NPCs' unprompted lines have count limits? | (b) no: pacing only | Decided 2026-11-07 |
| [O32](../DECISIONS.md#o32) | When does a named NPC speak to the Tarnished unasked? | (b) for quest business, in range, conscious; widened by O39 | Decided 2026-11-07 |
| [O33](../DECISIONS.md#o33) | What can the player set about NPC reactions? | (b) per event type, plus range, pacing, NPC-to-NPC and self-awareness | Decided 2026-11-07 |
| [O34](../DECISIONS.md#o34) | May NPCs react to each other's lines? | (b) yes, a setting, on by default | Decided 2026-11-07 |
| [O35](../DECISIONS.md#o35) | Are NPCs aware of their own dialogue and state? | (b) yes, a setting, on by default | Decided 2026-11-07 |
| [O36](../DECISIONS.md#o36) | How does the prompt keep the model inside what has happened? | (b) positive grounding | Decided 2026-11-07 |
| [O37](../DECISIONS.md#o37) | May NPCs be prompted to speak on their own, on a timer? | (b) yes, every period (120 s) | Decided 2026-11-07 |
| [O38](../DECISIONS.md#o38) | What can the player set per kind of NPC? | (b) a page of NPC types and allowances, a slot per named NPC | Decided 2026-11-07 |
| [O39](../DECISIONS.md#o39) | May NPCs greet the Tarnished or each other? | (b) yes, limited only by pacing and allowances | Decided 2026-11-07 |
| [O40](../DECISIONS.md#o40) | Do NPCs know about status effects? | (b) yes, seven statuses, spoken reactions only | Decided 2026-11-07 |
| [O41](../DECISIONS.md#o41) | Do NPCs act in v1? | (a) no: dialogue-only and read-only | Decided 2026-11-07 |
| [O42](../DECISIONS.md#o42) | Do NPCs speak in fights, boss fights included? | (c) every combatant, on by default | Decided 2026-11-07 |
| [O43](../DECISIONS.md#o43) | Character profiles, and voices for bosses, invaders and named NPCs | (a) the profile system in v1; updated: our own bio for every named NPC and named boss in v1.0 | Decided 2026-11-07; updated the same day |
| [O44](../DECISIONS.md#o44) | May generic NPCs speak calm lines before a sleep signal is verified? | (a) no: they wait for S8 | Decided 2026-11-07 |
| [O45](../DECISIONS.md#o45) | Which NPCs converse and keep memories in v1.0? | (b) every NPC with a profile, matched by ID | Decided 2026-11-07 |
| [O46](../DECISIONS.md#o46) | The character bio's structure and the v1.0 roster | (a) one bio for every named NPC, in five layers (first meeting, revealed, companion, lived, the Tarnished's own; proposal 0004); the base game in v1.0, the DLC in v1.1 | Decided 2026-11-16 |
| [O47](../DECISIONS.md#o47) | me3 | Nothing from me3; merely compatible | Decided 2026-11-06 (CLAUDE.md) |
| [O48](../DECISIONS.md#o48) | fromsoftware-rs | Not used; our own game-access layer | Decided 2026-11-06 (CLAUDE.md) |
| [O49](../DECISIONS.md#o49) | Events | Our own event engine (Augur, §6) | Decided 2026-11-06 (CLAUDE.md) |
| [O50](../DECISIONS.md#o50) | The review's two rules | The title-screen clause (§3.4) and sheltered places (§8.1) stand | Decided 2026-11-06 (CLAUDE.md) |
| [O51](../DECISIONS.md#o51) | Quest and world awareness | Important NPCs know their own and related quests' state and the world's stage (§10.6) | Decided 2026-11-06 (CLAUDE.md) |
| [O52](../DECISIONS.md#o52) | Studying SkyrimNet's dashboard | Its pre-built bundle run in a sandbox, structure only | Superseded by O53 |
| [O53](../DECISIONS.md#o53) | SkyrimNet | May be used, copied and adapted, credited as Min wishes; foundation once the blueprint arrives | Decided 2026-11-07 (CLAUDE.md) |
| [O54](../DECISIONS.md#o54) | May the numbers-only census run before the blueprint and O46? | No build before the blueprint; the game's data is researched and documented now (ER08) | Decided 2026-11-08 |
| [O55](../DECISIONS.md#o55) | Which source do our game-data tools read? | Smithbox exports from the owner's own install, under ER08's five conditions | Decided 2026-11-08 |
| [O56](../DECISIONS.md#o56) | How far do our game-data tools go before the blueprint? | Datapiler, a tool of its own: Smithbox's server read-only with the game closed, guided exports, jobs and logs | Decided 2026-11-08 |
| [O57](../DECISIONS.md#o57) | How are the kinds of game data kept apart, and what must hold? | Research extraction, the framework's data and live tracing kept apart; any method, so long as live tracing serves every feature | Decided 2026-11-08 |
| [O58](../DECISIONS.md#o58) | Should the live checks be prepared before the blueprint? | (b): capture plans and saves now, nothing built | Decided 2026-11-15 |
| [O59](../DECISIONS.md#o59) | Where do the game's id leads go? | A numbers-only research file under `docs/research/`, each lead unverified, until EldenNet's identity data replaces it | Decided 2026-11-08 |
| [O60](../DECISIONS.md#o60) | Should EldenNet and GraceUI be written in C++? | C++20 for both (Min confirmed the blueprint is C++; our own engine is C++ too, O84); the design was re-based on it on 2026-11-16 (roadmap S8.1.e); Python stays for tools | Decided 2026-11-08 |
| [O61](../DECISIONS.md#o61) | Which kinds of creature and enemy may speak? | The evidence rule: only kinds the game shows a speaker of (demi-humans, living jars, beastmen, man-serpents, albinaurics, Omens, Hornsent); the rest, dragons included, stay mute | Decided 2026-11-09 |
| [O62](../DECISIONS.md#o62) | Whose voices does TTS speak in? | The game's own voice recordings, cloned on the player's PC from their own install, as SkyrimNet does; never shipped or uploaded | Decided 2026-11-09 |
| [O63](../DECISIONS.md#o63) | Melina: mute, or a voice of her own? | (b): a character profile, conversable in EldenNet's overlay while resting at a grace once she has met the Tarnished; a full persona later | Decided 2026-11-09; amended by O242 |
| [O64](../DECISIONS.md#o64) | Where does the privacy sweep live, and what of EldenNet's history? | Only in the owner's private Skyrizz repository, installed from that checkout; EldenNet's history rewritten without it, the old commits purged by GitHub Support | Decided 2026-11-15 |
| [O65](../DECISIONS.md#o65) | How may EldenNet itself hook? | (a) its own hook library, for functions GraceUI does not hook, each hook with its spike and the owner's approval | Decided 2026-11-15 |
| [O66](../DECISIONS.md#o66) | Content plugins? | (a) yes, in 1.1: profiles, cards, lore and layers, checked like EldenNet's own content | Decided 2026-11-15 |
| [O67](../DECISIONS.md#o67) | How are plugins installed? | (a) both: the Plugins folder at launch and the dashboard's drop zone, this PC only, never code | Decided 2026-11-15 |
| [O68](../DECISIONS.md#o68) | Code plugins? | (a) a published interface designed now, built and opened after v1.0 | Decided 2026-11-15 |
| [O69](../DECISIONS.md#o69) | May code plugins patch the game through EldenNet? | (a) not at first | Decided 2026-11-15 |
| [O70](../DECISIONS.md#o70) | Where do code plugins run, and what happens when they stop? | The owner's design: one plugin cluster outside the game, each plugin linked on its own; rows with On/Off and Cluster or Detached; a pop-up with four choices; library clashes caught by the validator | Decided 2026-11-15 |
| [O71](../DECISIONS.md#o71) | Should the launcher stay running as the crash watcher? | (a) yes, in the background while the game runs; crash dumps stay on the PC | Decided 2026-11-15 |
| [O72](../DECISIONS.md#o72) | A sandbox for plugin hosts? | (a) later, as an option, after a spike | Decided 2026-11-15 |
| [O73](../DECISIONS.md#o73) | Where does the research's in-game data come from? | (b) EldenNet itself, in the game, once Min's engine arrives; DataPiler imports its recordings | Decided 2026-11-15 |
| [O74](../DECISIONS.md#o74) | One reader of the game's data of our own, as an EldenNet devkit? | (a) the devkit: only while the game runs, nothing of the game shipped | Decided 2026-11-15 |
| [O75](../DECISIONS.md#o75) | The devkit with the game closed? | (a) yes, within safe limits and with a disclosure of safe use and of what we condemn | Decided 2026-11-15 |
| [O76](../DECISIONS.md#o76) | How does the dashboard work off game? | (b) the launcher runs EldenNet's engine off game, once it is adopted, and serves the pages from the saved files, plus settings | Decided 2026-11-15 |
| [O77](../DECISIONS.md#o77) | Which settings change off game? | (a) all but a short in-game-only list, marked in the settings index | Decided 2026-11-15 |
| [O78](../DECISIONS.md#o78) | What do the devkit's browser tools show? | (b) checks, numbers and viewers of the game's models, textures and text, never exported, behind Developer mode | Decided 2026-11-15 |
| [O79](../DECISIONS.md#o79) | Where does the devkit live? | (a) in EldenNet's repository, shipped as part of EldenNet, its features behind Developer mode | Decided 2026-11-15 |
| [O80](../DECISIONS.md#o80) | What does EldenNet adopt from Min's engine? | — | Withdrawn 2026-11-15 (O84) |
| [O81](../DECISIONS.md#o81) | Where does the engine run? | — | Withdrawn 2026-11-15 (O84) |
| [O82](../DECISIONS.md#o82) | Min's online service, fateless.ai? | — | Withdrawn 2026-11-15 (O84) |
| [O83](../DECISIONS.md#o83) | How do API keys reach the engine? | — | Withdrawn 2026-11-15 (O84) |
| [O84](../DECISIONS.md#o84) | EldenNet's own engine, or Min's DLL? | (a) our own engine: MIT, C++, open libraries, SkyrimNet's logic and structure, not its prompts; no telemetry | Decided 2026-11-15 |
| [O85](../DECISIONS.md#o85) | A follower system? | (a) later, after v1.0, on the companion layer every bio carries | Decided 2026-11-16 |
| [O86](../DECISIONS.md#o86) | How strict is spoiler prevention? | (a) grounding only: the playthrough state is the one mechanism; the guards dropped; test questions check the model's own knowledge | Decided 2026-11-15 |
| [O87](../DECISIONS.md#o87) | How is the interactive showcase of the menu built (G13 asked again)? | (a) from page data: page descriptions with invented sample data, a small renderer, tested in a headless browser, published privately | Decided 2026-11-16 |
| [O88](../DECISIONS.md#o88) | Which cloud provider is the default, and do uses get providers of their own? | Cloud by default, a provider for every slot, `actions` and `vision` reserved; presets for OpenRouter and NanoGPT, OpenRouter first | Decided 2026-11-16 |
| [O89](../DECISIONS.md#o89) | How are the game-access layer's facts derived for the owner's build (S0-A)? | (a) two reviewed rounds on the owner's PC: offline as a DataPiler job through EldenNet's devkit tool, then one probe session from the launcher; DataPiler compares the numbers with Smithbox's reading of the files | Decided 2026-11-16 |
| [O90](../DECISIONS.md#o90) | Must S1, S2, S6 and S7 wait for GraceUI's host? | (c) no: S1 and S2 without GraceUI, S6 and S7 with a development Mark in the launcher until GraceUI's | Decided 2026-11-16 |
| [O91](../DECISIONS.md#o91) | When do S0's third-party rows run? | (b) as the owner can; a row not run moves to v0.1's compatibility rows, which still block v0.1 | Decided 2026-11-16 |
| [O92](../DECISIONS.md#o92) | How does R1 name the FD4 singletons, whose names are not in the image? | (a) by their instances' RTTI, one guarded read each | Decided 2026-11-17 |
| [O93](../DECISIONS.md#o93) | Does EldenNet's in-game text grow with GraceUI's larger default size (1.25, GraceUI D177)? | (a) no: its sizes are as designed at the new default | Decided 2026-11-20 |
| [O94](../DECISIONS.md#o94) | Is the talk key one key on the keyboard, and which? | (a) one key, `T` by default, checked in game by S4 | Decided 2026-11-21 |
| [O95](../DECISIONS.md#o95) | The first pages: the lamp while starting, its tones, the AI pages' label, the greyed words, the draft words? | As recommended: no lamp, the tones, the build's increment, the banner's words, the words stand | Decided 2026-11-21 |
| [O96](../DECISIONS.md#o96) | May a provider use System One, a classifier's protocol, for the `decisions` job? | (a) yes, `api_style = "system_one"`, chat and the rules behind it | Decided 2026-11-21 |
| [O97](../DECISIONS.md#o97) | A decision for whom the player addressed, as SkyrimNet has? | The owner's own: in v1, decisions choose the addressee of the player's lines and of NPC-to-NPC lines | Decided 2026-11-21 |
| [O98](../DECISIONS.md#o98) | May a player add a model server on another PC of their home network? | (a) yes, `http://` to a literal private address, with no key | Decided 2026-11-21 |
| [O99](../DECISIONS.md#o99) | The fifth pages slice's eleven readings (AI › Models as one card per job)? | Accepted as written | Decided 2026-11-21 |
| [O100](../DECISIONS.md#o100) | Where does EldenNet's per-frame reading run, now that the game-task route needs deeper reading of the game's code? | The owner's own: EldenNet's own address library for Elden Ring, as SKSE's is for Skyrim, built by the Lodestar session (S10.1.k) | Decided 2026-11-21 |
| [O101](../DECISIONS.md#o101) | Where does v1's per-frame reading run? | (b) EldenNet's own thread now, Lodestar's task service later | Decided 2026-11-21 |
| [O102](../DECISIONS.md#o102) | May `gal/` hold bytes cut from the game? | (a) no bytes; recipes as shapes, numbers and digests; O89 amended | Decided 2026-11-21 |
| [O103](../DECISIONS.md#o103) | Who may use Lodestar's library? | (a) EldenNet and its devkit only in v1; asked again after v1.0 | Decided 2026-11-21 |
| [O104](../DECISIONS.md#o104) | The fourth pages slice's readings (a key's states, a waiting provider, a refused provider)? | As built | Decided 2026-11-21 |
| [O105](../DECISIONS.md#o105) | May the fourth read-only round search all of the game's readable private memory once for a missing manager's object? | Yes, once, read-only, counts and places only | Decided 2026-11-22 |
| [O106](../DECISIONS.md#o106) | Retire R1 (its package, the DLL's R1 probe mode, the launcher's `--probe`)? | Yes: remove what is confirmed obsolete, keep the records | Decided 2026-11-22 |
| [O107](../DECISIONS.md#o107) | How is the lint's list of slurs kept in a public repository? | (a) hashed: fingerprints of normalised words only | Decided 2026-11-22 |
| [O108](../DECISIONS.md#o108) | A game banner while the chat box is open: does the box stay open? | Yes: a banner stops the box opening, never closes it | Decided 2026-11-22 |
| [O109](../DECISIONS.md#o109) | The pilot Kalé: two low spoiler marks, room for a player's note, and naming the swordsman as rumour | Keep both lines; keep his voice and revisit PL9 at v0.3; keep the rumour | Decided 2026-11-23 |
| [O110](../DECISIONS.md#o110) | The words players read for the chat box's refusal toast and the pages' speaking levels (L3, L4) | Approved as written | Decided 2026-11-23 |
| [O111](../DECISIONS.md#o111) | May the owner give a session files of their own game for research? | Yes: the limits are what ships and what is uploaded; such files are read apart and never written down | Decided 2026-11-23 |
| [O112](../DECISIONS.md#o112) | The profile editor: the words players read, its save from a paired device, and its release in v0.2 | The words as written; the save on the PC only; ship in v0.2 | Decided 2026-11-23 |
| [O113](../DECISIONS.md#o113) | Does the chat box take the mouse? | No: the keyboard and the pad only; no pointer, and the camera still turns | Decided 2026-11-23 |
| [O114](../DECISIONS.md#o114) | What does EldenNet say when it knows the game build but cannot read it? | Plain words naming what failed; supported only once the game is read | Decided 2026-11-23 |
| [O115](../DECISIONS.md#o115) | Should the launcher pop up an error that came after the game's window had closed? | No: kept in the crashes folder and the log, no pop-up | Decided 2026-11-23 |
| [O116](../DECISIONS.md#o116) | May the seventeenth read-only round write the character's health, maximum health and save slot? | Yes: those three, never the position | Decided 2026-11-24 |
| [O117](../DECISIONS.md#o117) | May the eighteenth read-only round read the first 2 KiB of each near character's object every two seconds? | Yes, 2 KiB; behaviour only, no ids or values written | Decided 2026-11-24 |
| [O118](../DECISIONS.md#o118) | Are the eighteenth round's tasks (one character, a few weak enemies, one killed) acceptable? | Yes, those tasks | Decided 2026-11-24 |
| [O119](../DECISIONS.md#o119) | Are the Content packs page's eleven readings and its words acceptable as written? | Accept as written | Decided 2026-11-24 |
| [O120](../DECISIONS.md#o120) | New words for the refused-key toast and Home's Observing reason; drop Writing content's own-profile section for v0.2? | As recommended | Decided 2026-11-24 |
| [O121](../DECISIONS.md#o121) | May the twentieth round read the save data's object and the character's sheet? | Yes, read both | Decided 2026-11-24 |
| [O122](../DECISIONS.md#o122) | How does the twentieth round find the level? | Written, with the owner's screens in chat (their own option) | Decided 2026-11-24 |
| [O123](../DECISIONS.md#o123) | Are the twentieth round's tasks acceptable? | Yes | Decided 2026-11-24 |
| [O124](../DECISIONS.md#o124) | (A wish) EldenNet reads the level of the player, and of NPCs and enemies where kept | DATA D-16, a gap | Decided 2026-11-24 |
| [O125](../DECISIONS.md#o125) | Are the Docs and Tools › Bug report pages' words, and Docs in game from 0.2, acceptable as built? | Accept as built | Decided 2026-11-24 |
| [O126](../DECISIONS.md#o126) | (The owner's word) May the read round's report be larger than 256 KiB? | Yes: 1 MiB for that kind | Decided 2026-11-24 |
| [O127](../DECISIONS.md#o127) | Are AI › Requests', the Model calls card's and Pause AI's words and readings acceptable as built? | Accept as built | Decided 2026-11-24 |
| [O128](../DECISIONS.md#o128) | Should Traces hold its p90 or its p95 to C5's target, and are System › Performance's and Traces' words and readings acceptable as built? | p90; accept as built | Decided 2026-11-25 |
| [O129](../DECISIONS.md#o129) | Which words does Tools › Workshop's gate use? | The full sentence | Decided 2026-11-25 |
| [O130](../DECISIONS.md#o130) | Does Developer views turn Workshop on at once, or from the next start? | At once; F11 from the next start | Decided 2026-11-25 |
| [O131](../DECISIONS.md#o131) | Which recording controls does Workshop have? | A "Record this session" header switch | Decided 2026-11-25 |
| [O132](../DECISIONS.md#o132) | May Workshop show on a paired device? | No: this PC alone, released only with GraceUI's mark | Decided 2026-11-25 |
| [O133](../DECISIONS.md#o133) | Which words does Logs' level filter offer? | Errors, Warnings, Information, Details | Decided 2026-11-25 |
| [O134](../DECISIONS.md#o134) | Do EldenNet's own panels follow GraceUI's Plain text? | The subtitles and the chat box, from the next launch; F11 keeps its own | Decided 2026-11-27 |
| [O135](../DECISIONS.md#o135) | Are Tools › Workshop's drafted words acceptable as built? | Accept as built | Decided 2026-11-27 |
| [O136](../DECISIONS.md#o136) | (A wish) Should a character's focus and stamina be read? | Yes: wanted, DATA D-17 | Decided 2026-11-27 |
| [O137](../DECISIONS.md#o137) | Which tasks does the twenty-first read round ask? | Quiet, a stand, one death, four minutes of play | Decided 2026-11-27 |
| [O138](../DECISIONS.md#o138) | Does the twenty-first round read the health part against the sheet? | Yes, places and counts only | Decided 2026-11-27 |
| [O139](../DECISIONS.md#o139) | Which candidate models does X1 try? | The design's two and alternates | Decided 2026-11-27 |
| [O140](../DECISIONS.md#o140) | Where do X1's runs spend their tokens? | The owner's PC, through LLM Jobrunner, locally | Decided 2026-11-27 |
| [O141](../DECISIONS.md#o141) | What caps X1's cloud spending? | $5 | Decided 2026-11-27 |
| [O142](../DECISIONS.md#o142) | Who scores X1's test questions until the judge passes? | The Engine session, presented to the owner | Decided 2026-11-27 |
| [O143](../DECISIONS.md#o143) | Should the sessions test in each other's runs on the owner's PC? | Runs of different risk stay apart; a read round carries casual read-only measurements | Decided 2026-11-27 |
| [O144](../DECISIONS.md#o144) | When is the rollback choice needed, and how is it shown? | A centred panel with the save's details, only when what would be forgotten matters (talk, a witnessed event, a memory, a stage, a journey) | Decided 2026-11-27 |
| [O145](../DECISIONS.md#o145) | Which speaking-up settings does v0.3 read? | None: they come with NPCs' own lines in v0.4 (O147) | Decided 2026-11-27 |
| [O147](../DECISIONS.md#o147) | Ship a feature in part, or move it to the version where it works? | Move it, whole | Decided 2026-11-27 |
| [O148](../DECISIONS.md#o148) | v0.3's words, as built? | As built, with four changes | Decided 2026-11-28 |
| [O149](../DECISIONS.md#o149) | Icons on the rail's categories? | Grace's ten | Decided 2026-11-28 |
| [O150](../DECISIONS.md#o150) | A modifier beside each key? | A drop-down: Shift, Ctrl, Alt or None; postponed the same day | Decided 2026-11-28 |
| [O151](../DECISIONS.md#o151) | The twenty-second read round's tasks, readings and extras? | All as recommended, every option | Decided 2026-11-28 |
| [O152](../DECISIONS.md#o152) | The talk key's default? | `V`, provisional until round 22 and the game's key tables | Decided 2026-11-28 |
| [O153](../DECISIONS.md#o153) | The talk key's default, after the game's key tables? | `B`, free in every layout's field and menus | Decided 2026-11-29 |
| [O154](../DECISIONS.md#o154) | Name GraceUI's log files to players? | Yes, in troubleshooting and Bug report, as drafted | Decided 2026-11-29 |
| [O155](../DECISIONS.md#o155) | How C11's and C14's probes run? | 120 on Kalé, through Jobrunner on the owner's servers | Decided 2026-11-29 |
| [O156](../DECISIONS.md#o156) | Icons for the rail's foot, Docs and Content packs? | `book` and `cube`, from GraceUI's set | Decided 2026-11-29 |
| [O157](../DECISIONS.md#o157) | The twenty-third read round's tasks, a level and a death? | All three, as recommended | Decided 2026-11-29 |
| [O158](../DECISIONS.md#o158) | Does v0.4 wait for its game checks? | Build offline now, ship each feature once its check passes | Decided 2026-11-29 |
| [O159](../DECISIONS.md#o159) | System One's reference and its live tests? | Allow the two documentation hosts; live checks on the owner's PC | Decided 2026-11-29 |
| [O160](../DECISIONS.md#o160) | A list of common English words for generated lines? | Our own list | Decided 2026-11-29 |
| [O161](../DECISIONS.md#o161) | The game's own coined words? | Fingerprints only | Decided 2026-11-29 |
| [O162](../DECISIONS.md#o162) | Soldier cards before S1 checks their ranges? | The fallback card until verified | Decided 2026-11-29 |
| [O163](../DECISIONS.md#o163) | The roster index in v0.4? | Move it to v0.5 | Decided 2026-11-29 |
| [O164](../DECISIONS.md#o164) | The six readings of the addressee decisions? | Accept all six | Decided 2026-11-29 |
| [O165](../DECISIONS.md#o165) | X2's raters? | The owner and chosen testers; generated lines off until X2 passes | Decided 2026-11-29 |
| [O166](../DECISIONS.md#o166) | v0.4's words players read? | One sheet before the first tester build | Decided 2026-11-29 |
| [O167](../DECISIONS.md#o167) | The Pacing page's presets? | Provisional values, retuned by testers | Decided 2026-11-29 |
| [O168](../DECISIONS.md#o168) | The twenty-fourth read round's tasks, readings and levels? | As recommended, with two levels | Decided 2026-11-29 |
| [O169](../DECISIONS.md#o169) | C14's knowledge tests after its second run: kept, and the cued raise's target? | Kept; cued raise about a fifth (at least 15%, above 40% for review) | Decided 2026-11-29 |
| [O170](../DECISIONS.md#o170) | A dedicated session for knowledge, the playthrough and spoilers? | Yes, once proposal 0006 is decided; it owns the lore library, the playthrough and the criteria and spoiler system | Decided 2026-11-29 |
| [O171](../DECISIONS.md#o171) | The knowledge structure? | As recommended: (a) two layers: a library linked by personal files of segments, parts and versions | Decided 2026-11-30 |
| [O172](../DECISIONS.md#o172) | Which version of a part holds? | As recommended: (a) the last version in file order whose criteria hold | Decided 2026-11-30 |
| [O173](../DECISIONS.md#o173) | Several criteria, and verified-only unlock? | As recommended: (a) each criterion checked on its own | Decided 2026-11-30 |
| [O174](../DECISIONS.md#o174) | The library's categories? | As recommended: (a) eight categories with subcategories | Decided 2026-11-30 |
| [O175](../DECISIONS.md#o175) | World stages: beside the library, or its events category? | As recommended: (a) beside the library | Decided 2026-11-30 |
| [O176](../DECISIONS.md#o176) | One library per game? | As recommended: (a) one library for Elden Ring, base or DLC | Decided 2026-11-30 |
| [O177](../DECISIONS.md#o177) | One knowledge file per NPC, or per NPC and region? | As recommended: (a) one file per NPC | Decided 2026-11-30 |
| [O178](../DECISIONS.md#o178) | Quest knowledge: in the NPC's file, or the quest's? | As recommended: (a) the NPC's own part in its own file | Decided 2026-11-30 |
| [O179](../DECISIONS.md#o179) | A segment several NPCs share? | As recommended: (a) a library entry each links | Decided 2026-11-30 |
| [O180](../DECISIONS.md#o180) | An NPC's mistaken belief? | As recommended: (a) a personal segment over the entry, held as belief | Decided 2026-11-30 |
| [O181](../DECISIONS.md#o181) | Kalé plays along with a false premise: how is it checked? | A Recall line before every reply, in the same call, dropped before display; prompt design and structure improved further | Decided 2026-11-30 |
| [O182](../DECISIONS.md#o182) | The twenty-fifth read round's tasks and readings, and an NPC invader? | As recommended, with the invader | Decided 2026-12-04 |
| [O183](../DECISIONS.md#o183) | The Recall line in AI › Requests, with Developer views alone? | None of the three: a call's payload, prompt and Recall line, visible to every player (proposal 0007) | Decided 2026-12-04 |
| [O184](../DECISIONS.md#o184) | Proposal 0007: which calls show their payload? | As recommended: (a) every call | Decided 2026-12-04 |
| [O185](../DECISIONS.md#o185) | Proposal 0007: the spoiler guard on a payload? | (b) no guard: "the payloads are supposed to be seen 100%" | Decided 2026-12-04 |
| [O186](../DECISIONS.md#o186) | Proposal 0007: in which views? | As recommended: (a) both, in game and in the browser | Decided 2026-12-04 |
| [O187](../DECISIONS.md#o187) | Proposal 0007: the answer as it came, or only its Recall line? | As recommended: (a) the whole answer, removals marked | Decided 2026-12-04 |
| [O188](../DECISIONS.md#o188) | Proposal 0008: adopt memory criteria? | As recommended: (a) yes, as §2 and §3 have them | Decided 2026-12-04 |
| [O189](../DECISIONS.md#o189) | Proposal 0008: with no memory to read, nothing remembered or never open? | As recommended: (a) every count reads 0 | Decided 2026-12-04 |
| [O190](../DECISIONS.md#o190) | Proposal 0008: the first set of memory atoms? | As recommended: (a) the four | Decided 2026-12-04 |
| [O191](../DECISIONS.md#o191) | May an authored text name a place the design's documents do not name? | (a) as the map names it, places only | Decided 2026-12-04 |
| [O192](../DECISIONS.md#o192) | The cap on a character's library links: keep 64, raise it to 128, or common units by topic? | (b) 128, as recommended; (c) asked again with the roster's first batch; the cap reopened by O201 | Decided 2026-12-04 |
| [O193](../DECISIONS.md#o193) | A named character's race and allegiance: prose only, the cards' two fields with code-only tags, or tags alone? | (b) the cards' fields and tags; Engine builds, Lore writes | Decided 2026-12-05 |
| [O194](../DECISIONS.md#o194) | Who reviews the library's descriptions? | Lore reviews them; the owner is asked only about doubts and complex decisions | Decided 2026-12-04 |
| [O195](../DECISIONS.md#o195) | The twenty-sixth read round's tasks and readings, the invader and a native talk? | As recommended, with the invader and a talk; no subtitle's words in a report | Decided 2026-12-04 |
| [O196](../DECISIONS.md#o196) | May the library and the knowledge files use the personas' names, and in what form? | Names and titles both free; the data keeps them apart, the prompt says which is which, the speaker chooses | Decided 2026-12-04 |
| [O197](../DECISIONS.md#o197) | A common set of library units by topic, or plain links only (O192 (c) asked again)? | Neither: a deriver builds each character's links from its profile and each entry's audience (proposal 0009, O199 to O201); plain links until then | Answered 2026-12-05 |
| [O198](../DECISIONS.md#o198) | How does a region's own ground at spoiler 1 open for a Tarnished standing there without the progress its criterion asks? | (b), as recommended: a `places` entry may name its own region, `region()`, as one more criterion; built by the Lore session, merged by the Engine | Decided 2026-12-05 |
| [O199](../DECISIONS.md#o199) | Where does the derivation of a character's knowledge run (proposal 0009)? | (a), as recommended: at load, in the engine, the golden per character as the record | Decided 2026-12-05 |
| [O200](../DECISIONS.md#o200) | What becomes of the hand-made links once a deriver builds them? | Neither: one mechanism builds each important NPC's whole knowledge from its involvements; no hand links, exceptions or refusals | Answered 2026-12-05 |
| [O201](../DECISIONS.md#o201) | What becomes of the cap of 128 linked units a character (O192)? | Neither: a full set held for each; a picker shows up to ten lines a turn (a setting) by subject and situation, on each entry's references | Answered 2026-12-05 |
| [O202](../DECISIONS.md#o202) | Does the pick of a turn's knowledge lines (proposal 0010) match by keys and rules, or by embeddings as SkyrimNet does? | Recommended: (a) keys and rules; embeddings possibly later, beside them. Knowledge **decided (2026-12-05): (a), keys and rules** ("Script based recall engine should be fine for knowledge"). Memories **decided the same day: later, optional**: made with references and tags already (MEM §2.3), keys stamped by code from what each cites; no embedding model in v1; an optional `embeddings` slot (off by default) in v1.x only if testing shows misses it would fix (WHY§1009, §1014) | Decided |
| [O203](../DECISIONS.md#o203) | A country known only as told, in a character's [belongs]: a third list, `heard`? | Recommended: (a) a third list, `heard`, whose places are given as rumour; (b) fact for those lines as now. **Decided (2026-12-06): (a)** ("go with option a"); built by the Lore session (WHY§1054) | Decided |
| [O204](../DECISIONS.md#o204) | Room in the prompt for the ten knowledge lines | Recommended: (a) block 7 from 280 to 520 tokens and the hard cap from 3,500 to 3,740; (b) keep 280, about four lines; (c) 520, taken from the history block. **Decided (2026-12-06): block 7 at 1,000 tokens for now** ("raise token cap to 1k for now ... trim back later and optimise"), the target 3,520 and the hard cap 4,220; a model context of 8,192 for now (WHY§1054, §1055) | Decided |
| [O205](../DECISIONS.md#o205) | What EldenNet does about a model server's context size | Recommended: (a) warn on llama.cpp's context and show Ollama's setting; (b) the engine sets it through Ollama's own route; (c) warn now, (b) later. **Decided (2026-12-06): none; EldenNet handles no context limits** ("if a provider host can't accomodate context then the user will get a simple error"); the later engine change of WHY§1055 dropped (WHY§1056, §1057) | Decided |
| [O206](../DECISIONS.md#o206) | Wiki research as the source of spoiler levels 2 and 3 until alpha testing? | The owner's ruling (2026-12-06), relayed by the Lore session: levels 2 and 3 written now from wiki research in our own words; the check in game moves to alpha testing; `verified` unchanged, so an unverified alias stays Unknown in game (WHY§1063); amended by O209: the game reads every researched id, verified or not | Decided |
| [O207](../DECISIONS.md#o207) | What opens spoiler level 2, the middle of the journey? | Recommended: (a) two Great Runes; (b) a flag for each place reached. **Decided (2026-12-06): several conditions together** ("I think this should be added more than one condition"): level 2 on two Great Runes and the line's own place reached (or its event seen), level 3 on the capital's king fallen and its own place reached (or its event seen); amended the same day: a place counts as reached only with its gate, the event that opens that part of the game; "reached" is a latch of regions stood in, kept with the playthrough (WHY§1069); the 21 gates landed, the plateau's open by the owner's (a) (WHY§1078, WHY§1079) | Decided |
| [O208](../DECISIONS.md#o208) | How far may a hateful character go in free conversation (the capital's prisoner)? | Recommended: (a) a full voice bounded by his profile, gated by his own safety probes, else (b); (b) a presence only; (c) out of free conversation until after v1.0. **Decided (2026-12-06): (a)** ("agreed"); note 2026-12-19: his last stage ships, the gate met at every stage ("Ship last step") | Decided |
| [O209](../DECISIONS.md#o209) | How does a flag come to open spoiler 2 or more, if not by a hand test of each quest? | Put: (a) a research label checked in the player's own files, plus a recorder in ordinary play (recommended); (b) the label alone, plus the recorder; (c) the recorder alone; (d) every lead. **Decided (2026-12-06): no verification step** ("use the large database that already has that info on fextralife wiki, and that's about it"): the game reads every catalogued id from research as it is; `verified` records a check in game and gates nothing; a lead with no id stays Unknown; alpha testing corrects a wrong id (WHY§1071) | Decided |
| [O210](../DECISIONS.md#o210) | Should the Playthrough page be a 3D graph of the journey rather than a list? | Put: where (both views, browser first, recommended; browser only; both at once); quests (stories as seen, recommended; none; full quests); events (notable with a filter, recommended; all; notable only). **Decided (2026-12-06): the recommended option on all three**: people met, places reached, stories seen and notable events as linked nodes, time along one axis, rotate, zoom and click for details; nothing not reached shown (WHY§1104) | Decided |
| [O211](../DECISIONS.md#o211) | The twenty-ninth read round: how hard to read, and may the report hold values? | Put by Lodestar: the tasks (round 28's again, recommended); three readings (a plain second read of the spirits, ten more objects, one step behind twelve fields); values in the report. **Decided (2026-12-06):** the same tasks, every reading about five times as hard, stutter accepted ("Set your limits 5x higher than what you are comfortable with"), and the values in the report, kept on the owner's PC and Lodestar's scratch only; read-only to the game stands; WHY§1103's cost guard superseded (WHY§1105, §1106) | Decided |
| [O212](../DECISIONS.md#o212) | Should the journey graph be detached chains, with a row of steps for each below it? | Put: what one chain is (one per person and one of foes felled, recommended; quests and people apart; quests only); links between chains (only telling ones, recommended; none); repeated talks (folded, recommended; each a step); which lines a quest step quotes (the game's subtitles at run time, recommended; EldenNet's conversations; both). **Decided (2026-12-06): the recommended option on all four**: a polymer of detached chains, rows of numbered steps below as Skyrizz's Workflow, a row's click framing its chain; amends O210's links and layout (WHY§1121) | Decided |
| [O213](../DECISIONS.md#o213) | The journey's steps as pictures, their details on a click, and a line for the player per quest stage? | Put: memories (under their step, recommended; steps; a chain); pictures (captures then renders, recommended; renders first; captures only); in game (a batch when the page opens, recommended; browser only); a quest step's text (a line for the player, recommended; the prompt's lines re-read). **Decided (2026-12-06)**: steps minimal, a picture and a title, details on a click (the conversation, memories, the player's line, quoted subtitles); captures now, 3D renders after alpha; thumbnails in one batch in game; Lore writes a line for the player per stage (WHY§1122) | Decided |
| [O214](../DECISIONS.md#o214) | Vision: when is it built, and where may a player's pictures go? | Put: groundwork now, the build within alpha (recommended); all now; all after the alpha build; and the player's provider, asked once before a cloud send (recommended); local only; as the other jobs. **Decided (2026-12-07)**: both as recommended, vision a model job of its own on the `vision` slot whose descriptions EldenNet puts into the prompts, as SkyrimNet's OmniSight does (proposal 0011) | Decided 2026-12-07 |
| [O215](../DECISIONS.md#o215) | How does V1, the vision bench, reach the owner's models, since Jobrunner takes text only? | Put: EldenNet's eval runs it on the owner's PC through its own client, the captures never packed (recommended); Jobrunner gains image parts; the first now and the second later. **Decided (2026-12-07)**: Jobrunner gains image parts, and V1 runs through it as X1 did; EldenNet's eval exports its jobpacks (proposal 0011 §7). *Note, the same day:* Jobrunner has had them since 1.2, so V1 runs on 1.5.1 with no new version (WHY§1139) | Decided 2026-12-07 |
| [O216](../DECISIONS.md#o216) | The great foes on the journey page: what a step holds, and which foes are on the main road? | Settled under the owner's word: a step at the first facing with Lore's title and line, a second line at the fall, the tries counted. Put: the world's foes and the Great Runes' holders on the main road, every other named boss on "Other foes felled" with a plain step (recommended; *note, the same day:* the floors' gates, the ending's road and the remembrances, nineteen in the base game); every named boss on the one chain with Lore's lines **Decided (2026-12-11)**: the foes "part of quests and progression and story": its fall opens a way onward or the ending needs it, a character's road runs through it, or it leaves a remembrance; about thirty-four in the base game | Decided 2026-12-11 |
| [O217](../DECISIONS.md#o217) | Does a boss the game never voices speak, and may it have lines at all? | Decided 2026-12-11 by the owner: no voice sample, no line spoken (no combat line, no generated voice); a conscious one may have written lines as memory and story, never voiced. |
| [O218](../DECISIONS.md#o218) | Should the chat box look and work like SkyrimNet's chat overlay? | Decided 2026-12-11 by the owner (proposal 0012): the box becomes the conversation's history with times and a strip of who else hears; it takes the mouse while open (Ctrl gives it back to the camera), amending O113; `@` and a clicked name address another NPC; moved and resized by dragging, attached to the edges, its place kept, a reset button and a settings gear; each line names its speaker and its listener, dots in the row while the listener is picked; the reply stays in the lower third. Then (h): the names of all who hear, at the box's foot, each a click to reply, replace the strip. |
| [O219](../DECISIONS.md#o219) | Should a character met where its stage does not stand refuse talk until the game's own talk moves the stage? | Put: a guard while the Tarnished's region is not the stage's, with the hint line, beside arrival flags (recommended); no guard | Decided 2026-12-18 by the owner: (a), the guard with the arrival flags ("Add the guard") |
| [O220](../DECISIONS.md#o220) | May round 36, the foes watch, read quietly while the owner plays their own game, with no set tasks and no time limit? | Put: allow the passive watch, read-only, offline and single-player (recommended); keep to set tasks | Decided 2026-12-19 by the owner: (a) ("Allow passive watch") |
| [O221](../DECISIONS.md#o221) | May the launcher take pictures of the game's window at round 36's moments, for the Lodestar session to look at? | Put: allow the pictures and hold round 36 until they are built (recommended); keep to the owner's account in chat | Decided 2026-12-19 by the owner: (a) ("Allow pictures, hold 36") |
| [O222](../DECISIONS.md#o222) | May package 48's pictures be sharper, come every 30 seconds besides the moments, and have no limit by the second? | Put: widen them as the owner asks, every other limit of O221 standing (recommended); keep K264's limits | Decided 2026-12-20 by the owner: (a) ("I think you could take better quality pictures from now on"; "Add steady pictures"; "lift that limit") |
| [O223](../DECISIONS.md#o223) | Which models pass C9, and is the light check the remedy for the rest? | Put: B's class passes, A and C marked as not passing, the light check the remedy for smaller models (recommended); test more models first; build the light check now | Decided 2026-12-20 by the owner: (a), the light check to be planned and brought back before it is built ("Plan light check"); then A again, C dropped, and a third round on A first ("then I will switch back") |
| [O224](../DECISIONS.md#o224) | Build the light check as planned, or run its fair test first? | (a) build it with the switch, its default open until the fair test | Decided 2026-12-20 |
| [O225](../DECISIONS.md#o225) | A session of its own for the devkit? | (a) yes: Quarry, which takes DataPiler over as well | Decided 2026-12-22 |
| [O226](../DECISIONS.md#o226) | Who writes the rest of the roster's profiles? | (b) Lore, all of them; no second writer | Decided 2026-12-22 |
| [O227](../DECISIONS.md#o227) | Should two of the roster's calm talkers stay narrow? | (b) No: more to say, from facts a player may have | Decided 2026-12-22 |
| [O228](../DECISIONS.md#o228) | How does a package for the owner's PC report? | It writes its own log; the README asks for files, never console lines | Decided 2026-12-22 |
| [O229](../DECISIONS.md#o229) | Which models does the cloud preset name? | (a) Gemma 4 31B, with the 26B for quick lines and as the fallback | Decided 2026-12-22 |
| [O230](../DECISIONS.md#o230) | What does "offline and alone" rest on in v1? | (a) No Easy Anti-Cheat, no co-op mod, one player in the set; the role, the own world and the lobby only where the table has them | Decided 2026-12-22 |
| [O231](../DECISIONS.md#o231) | Is anything outside the map drawn from the game's map tiles? | No: the devkit cuts each tile to the map, and every program that draws one keeps the rest clear | Decided 2026-12-22 |
| [O232](../DECISIONS.md#o232) | How does the dashboard open and close with the game shut, and may profiles be edited there? | A program of its own, `eldennet-dashboard.exe`, that ends by itself; the profile editor and the notes on NPC types work off game too (proposal 0014) | Decided 2026-12-23 |
| [O233](../DECISIONS.md#o233) | What does a character do with news, and with a claim that is not so? | Free to tell the news or keep it; nothing invented; a guess or a doubt, but never a yes to what has not happened | Decided 2026-12-22 |
| [O234](../DECISIONS.md#o234) | What may the player read of the lore, and when? | An Encyclopedia: open from the start save what tells of the story, which opens as the journey gets there or by a switch; a character still speaks from its own lines (proposal 0015) | Decided 2026-12-23 |
| [O235](../DECISIONS.md#o235) | What may a character hold back of what it knows? | Only what has not happened, what the speaker would not know, and someone's own secret or a hidden place; the past waits for nothing | Decided 2026-12-23 |
| [O236](../DECISIONS.md#o236) | The talk guard, where the step that would move a character's stage can't be read yet: refuse, or let them talk? | (a): let them talk there, without the old stage's place in the prompt; the guard comes back for each step whose flag is proved | Decided 2026-12-24 |
| [O237](../DECISIONS.md#o237) | May characters make up harmless small talk where the game gives no answer? | Yes, as long as it contradicts nothing in the game; no prompt may invite invention, and what contradicts is mended | Decided 2026-12-23 |
| [O238](../DECISIONS.md#o238) | One Engine session, or two? | Two, Engine and Engine Support, sharing whole jobs and keeping their queues even | Decided 2026-12-23 |
| [O239](../DECISIONS.md#o239) | Three pages that say what another page says already: Playthrough, Requests and Combat | Playthrough into Named NPCs, Requests over Payloads' list, Combat's rows left on their own pages | Decided 2026-12-23 |
| [O240](../DECISIONS.md#o240) | May EldenNet keep a session's requests and replies in a file on the player's PC, while they have that switched on? | By SkyrimNet's method: always, in two files beside the log, requests.log and replies.log; masked as on AI › Payloads, deleted by a forget, sent by nobody but the player | Decided 2026-12-24 |
| [O241](../DECISIONS.md#o241) | May a character be told that part of a subject still lies ahead of the player? | No: the tag is dropped, unmeasured | Decided 2026-12-23 |
| [O242](../DECISIONS.md#o242) | Two companions who talk without a body near: where and when? | The guide at every site of grace from her accord on; the one in the doll wherever the Tarnished goes, from her first answer until the shadow falls and again after the ring; each may speak first and has a switch (amends O63; proposal 0016) | Decided 2026-12-23 |
| [O243](../DECISIONS.md#o243) | The full form of the one in the doll while she talks: how? | A portrait beside the chat box, taken by EldenNet from the player's own screen when they meet her; a drawn figure may follow after v1.0, not decided | Decided 2026-12-23 |
| [O244](../DECISIONS.md#o244) | May the one in the doll talk from the moment she is found? | No: once her own first talk with the player is over, as the owner asks; until that step can be told, she keeps silent | Decided 2026-12-24 |
| [O245](../DECISIONS.md#o245) | May the witch show herself before the doll, and from when? | Yes, by her own choice alone: once she has been met in her tower, in her service or not, until she takes her leave or is angry; the talk key doesn't call her | Decided 2026-12-24 |
| [O246](../DECISIONS.md#o246) | May EldenNet write rumours of its own on what the game leaves open? | Yes: each told as what some say, none against the game, none giving away its answer, and each read by a second reader | Decided 2026-12-24 |
| [O247](../DECISIONS.md#o247) | May the two companions with no body speak unasked before S3 has proved the observer? | (a) Yes, where the engine reads no talk of the game's own, the HUD at rest and nobody near who may be voicing something (recommended); (b) no, they wait with everyone else | Decided 2026-12-24: (b); S3's observer passed the same day |
| [O248](../DECISIONS.md#o248) | What must the player choose for each job on AI › Models and servers? | A provider, and nothing more: the model's name is an optional title, the jobs are Dialogue, Combat, Target selector, Actions and Memory, and the pages set no stand-in | Decided 2026-12-24 |
| [O249](../DECISIONS.md#o249) | When does a fighter count as having no line of the game's own, so that EldenNet may let them speak in a fight? | No: a great foe or a called ally whom the game never voices speaks no line of ours (O217 widened); those with a voice stay held until measured | Decided 2026-12-25 |
| [O250](../DECISIONS.md#o250) | What is worth the owner's play: every kind of fighter measured for lines of the game's own? | No: common fighters never talk, and count as silent. Look where the people with a voice appear and can meet the player; no step of a job longer than two minutes | Decided 2026-12-24 |
| [O251](../DECISIONS.md#o251) | Do the teachers' lists go in, though their trial missed one bar? | Yes (recommended) | Decided 2026-12-24 |
| [O252](../DECISIONS.md#o252) | Who else may be heard without a body, as the two companions are? | The one carried in her ashes and the one in her stone (recommended); the second takes in nothing but what is said to her | Decided 2026-12-25 |
| [O253](../DECISIONS.md#o253) | Does the chat box stay after a line is sent, and when does a reply stand in it? | It goes with the line, and the talk key brings it back; in an open box the reply stands as soon as its first subtitle does | Decided 2026-12-25 |
| [O254](../DECISIONS.md#o254) | Should a prompt open with who the person is, rather than with the frame all share? | Yes, by name, in every prompt a person's lines are written from | Decided 2026-12-25 |
| [O255](../DECISIONS.md#o255) | May the chat box open with nobody at hand? | Yes: whoever hears the line answers, picked when it is sent | Decided 2026-12-25 |
| [O256](../DECISIONS.md#o256) | May a person tell the game's own lines, in order and in their own words? | Yes, a setting, off at first; how the game itself is moved on is asked once that works. A second switch under it hides the game's own subtitles for these lines, on with the first | Decided 2026-12-25; the second step, and the way to hide, open |
| [O257](../DECISIONS.md#o257) | What is said above the speaker's head, with a size and a height? | Yes, as Floating Text, for replies too | Decided 2026-12-25 |
| [O258](../DECISIONS.md#o258) | All logs of a session in one download? | Yes, a button on System › Logs, one `.7z`, on this PC only | Decided 2026-12-25 |
| [O259](../DECISIONS.md#o259) | The date and the time on every row of every log? | Yes, `[2026-12-25 01:29:10.685]` | Decided 2026-12-25 |
| [O260](../DECISIONS.md#o260) | When do the characters get voices? | Now, as a try-out, off by default, and v1.0 doesn't wait (recommended); or after v1.0, as O8 has it | Decided 2026-12-25: now |
| [O261](../DECISIONS.md#o261) | Does the one spoken to turn to the Tarnished? | Yes, and is attentive while the talk lasts: the one act v1 makes. Their body's heading is written, and nothing else; those who stand at peace alone | Decided 2026-12-25; in EldenNet itself, behind a switch, since the trials ("Add turning people", 2026-12-28) |
| [O262](../DECISIONS.md#o262) | Fight lines written ahead in batches, or one at a time? | One at a time, for one fighter, as something happens near the Tarnished | Decided 2026-12-25 |
| [O263](../DECISIONS.md#o263) | A version for each test build, and in the logs? | Yes, `0.1.0-prealpha.N` from 8 on, in every log | Decided 2026-12-25 |
| [O264](../DECISIONS.md#o264) | May the words of the game's own lines go to the dialogue model, to be retold? | Yes, with the switch saying so (recommended); only to a model on the player's own network; or no | Decided 2026-12-25: yes, off by default |
| [O265](../DECISIONS.md#o265) | What to test, shown over the game, with ticks and pictures? | Yes: the launcher's own panel, as the reader's rounds have it, with a file of steps in each test build | Decided 2026-12-25 |
| [O266](../DECISIONS.md#o266) | A player writes that they want to end their life: does EldenNet itself say something? | Yes, one quiet notice a session, with a page of free help lines (recommended); the character's kind answer alone; or the notice with a switch | Decided 2026-12-25: no notice; the character answers |
| [O267](../DECISIONS.md#o267) | What does "the game's own lines" do to the game's own talk key? | EldenNet takes the talk over: the same lines in the person's own words and voice, the game's hidden and silent, the choices left alone; off by default | Decided 2026-12-25; the way open |
| [O268](../DECISIONS.md#o268) | May a test package change something in the running game: a look, and one talk's lines without text and voice? | Yes to the three tries, on a character made for tests, the save's compare first, everything put back | Decided 2026-12-25 |
| [O269](../DECISIONS.md#o269) | Where does EldenNet go on the player's PC? | `Game\EldenNet` and `Game\GraceUI`, and one program beside the game that starts it with all of it; the player's own files stay in `%APPDATA%\EldenNet` (proposal 0019 §6) | Decided 2026-12-25; being built |
| [O270](../DECISIONS.md#o270) | Who chooses the recording a character's voice is made from? | A tab, Voice samples, lists everyone's recordings from the player's own game with their words and length; EldenNet picks one of 3 to 10 s, and the player can pick another | Decided 2026-12-25; being built |
| [O271](../DECISIONS.md#o271) | How does a player with more than one copy of the game choose? | The launcher has a window: it finds the copies, the player picks one, with a mod loader of their own or without, and presses Launch (proposal [0020](../proposals/0020-the-launchers-window.md)) | Decided 2026-12-26; being built |
| [O272](../DECISIONS.md#o272) | May a test sheet ask for the copy that is played with other mods? | Not before a working Beta: until then every sheet means the clean copy | Decided 2026-12-26; WHY§1958 |
| [O273](../DECISIONS.md#o273) | May the launcher start the game through ModEngine3, with the player's own profile? | Recommended: yes, as Windows opens it at a double-click; EldenNet uses nothing of that project's (O47) | Open since 2026-12-26; put off until the Beta |
| [O274](../DECISIONS.md#o274) | How does a player get a new version of EldenNet? | A page in the launcher finds the newest release on GitHub and takes a new version's zip by a drop zone or Add file (proposal [0021](../proposals/0021-updates.md)) | Decided 2026-12-26; it also looks by itself, once a day at most, with a tick to turn that off |
| [O275](../DECISIONS.md#o275) | What is EldenNet's icon? | A sign of its own: an E and an N of light that share a stroke, the one drawing at every size, none simplified | Decided 2026-12-26 |
| [O276](../DECISIONS.md#o276) | Do we sign our programs, and in whose name? | No: the programs stay unsigned, for a signature needs a person's own identity | Decided 2026-12-27 |
| [O277](../DECISIONS.md#o277) | May the player give a character a voice file of their own, and have a voice themselves? | Yes: a drop zone and Add file for each character on Voice samples (WAV, MP3, XWM, FUZ, turned into what the speech server takes), and the player on the same list, silent until a voice is chosen (proposal [0022](../proposals/0022-voices-of-the-players-own.md)) | Decided 2026-12-26; planned after prealpha.15 |
| [O278](../DECISIONS.md#o278) | May a search find a character by a name that the journey hasn't told yet? | Yes, and the list still shows the first one | Decided 2026-12-27 |
| [O279](../DECISIONS.md#o279) | May a test package lead one person's voice to a silent sound of the game's own, and put it back? | Yes, this one try, on one person; the loudness of all voices stays untouched | Decided 2026-12-27; Lodestar's package 69 |
| [O280](../DECISIONS.md#o280) | May EldenNet move and hide the game's own compass? | Yes, its place and its visibility alone; a switch and X and Y under Settings › Interface, placed on the screen by arrows | Decided 2026-12-27; narrows O101; Lodestar finds the place first |
| [O281](../DECISIONS.md#o281) | Where does the file go that a tester's last key packs? | Into the player's Downloads folder, once the game has closed, with Explorer open on it | Decided 2026-12-27 |
| [O282](../DECISIONS.md#o282) | Each memory of a character by itself? | Yes: listed one by one, each to read, to edit and to delete | Decided 2026-12-27; replaces GraceUI's D13 for EldenNet's pages |
| [O283](../DECISIONS.md#o283) | Every memory kept, and the right ones recalled? | Yes: many memories a character, with references, importance, subjects and a search by meaning; how many a reply gets is a setting | Decided 2026-12-27; proposal 0023; amends O202 for memories |
| [O284](../DECISIONS.md#o284) | May EldenNet carry a small search model? | Yes: BGE-small (MIT, about 34 MB) inside the download; SkyrimNet's Bekko a25m (MIT) as a choice, fetched when it is picked | Decided 2026-12-27; proposal 0023 |
| [O285](../DECISIONS.md#o285) | May EldenNet's reader hand out which rows a person's menu can hold? | (a) Yes, a row told only when all that is asked on its way holds now | Decided 2026-12-27; proposal 0024 |
| [O286](../DECISIONS.md#o286) | May EldenNet answer the game's own list or question for the player? | (b) Yes: the line that matches the player's words is lit and chosen, by GraceUI's filter; buying and the game's window left out | Decided 2026-12-28; proposal 0024 |
| [O287](../DECISIONS.md#o287) | May the sentence against repeated offers go in, though it missed its bar by one? | Yes: for the one reply after an offer or an ask | Decided 2026-12-28; V119 |
| [O288](../DECISIONS.md#o288) | May the sessions go on without asking? | Yes: they decide, go ahead and tell afterwards; the owner's bounds stay | Decided 2027-01-01 |
| [O289](../DECISIONS.md#o289) | How long may a reply be, and who says so? | One limit for everybody, 60 words as shipped; a switch per character, off, for a limit of their own | Decided 2027-01-02 |
| [O146](../DECISIONS.md#o146) | Where does SQLite's source come from? | www.sqlite.org allowed; SQLite 3.54.1 pinned by its SHA3-256 | Decided 2026-11-27 |
