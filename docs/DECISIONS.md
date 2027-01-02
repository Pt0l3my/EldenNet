# Owner decisions

The project owner's decisions on EldenNet, binding, one entry each, numbered O1 onwards. This file is the one
record of them: [DESIGN §19](design/DESIGN.md#19-decisions-for-the-project-owner) is its index, and every O-number the
design cites is an entry here. GraceUI's decisions are in GraceUI's own `docs/DECISIONS.md` (G1 onwards); those that
change EldenNet are listed in GraceUI's `docs/eldennet-changes.md` and are recorded here, in the last section, when
EldenNet takes them up.

- **Ids.** An id is never renumbered or reused. O1–O46 are the questions DESIGN §19 put to the owner, in its order.
  O47–O53 are owner decisions first recorded in CLAUDE.md (O52 in a rule it has since replaced), which predate §19's
  table or sit outside it; they take the next ids in the order they were made. O54 onwards are later questions.
- **An entry** gives the date and status, the question as it was put (with its options), what was decided, the
  owner's own words where they were recorded, and what it amends. A bare section sign (§6, §7.8) means a section of
  DESIGN.md; ARCH, NPC and MEM are its detail documents, SN and ER the research notes, and the other codes (spikes
  S0–S10, criteria C, risks K) are the design's.
- **Changes.** A later decision may refine, widen or supersede an earlier one, and says so under **Amends**. The
  earlier entry keeps its text as decided, with a dated note under **Later changes**; the question stays as it was
  put. Where a question was re-worded before the owner answered, the entry gives the wording that was answered and
  notes the first one.
- **O1–O24** were the design's recommended defaults; the owner accepted them together on 2026-11-06
  ([process/review.md](design/process/review.md) §4.3), so they record the default as accepted, with no words of the
  owner's own.
- **A new question** takes the next free id: an entry here marked **Open**, with the question, its options and a
  recommended default, and a row in DESIGN §19's index. The owner's answer is recorded in the entry with its date and
  their words, and the index row is updated.
- "The Tarnished" is the player's character.

## By date

- **2026-11-06.** O47–O49 (no me3, no fromsoftware-rs, our own event engine), before the design. O1–O25 and O50 (the
  design's defaults, the review's two rules and the overlay pin). O26, O27 and O51 (game text in another language,
  pattern notes, quest and world awareness). O28 and O29 (news raised unprompted; test everything early).
- **2026-11-07.** O31–O42 (speaking up, pacing, reactions, autonomy, NPC types, greetings, status effects, no actions,
  combat dialogue) and O52 (studying SkyrimNet's dashboard). O30, O43 and O44 (which reactions raise news, character
  profiles, calm lines and sleep), raised by O28 and by O31–O42. O43's update, O45 and O53 (the full roster, free conversation with memories,
  building on SkyrimNet), which superseded O52.
- **2026-11-08.** O54 (no build before the blueprint; the game's data researched and documented now) and O55
  (Smithbox as the source our tools read, under ER08's five conditions). O56 (how far our tools go before the
  blueprint: DataPiler, a tool of its own; a dry run first). O57 (three kinds of game data; live tracing for every feature). O58 put to the owner (preparing the live
  checks before the blueprint). O59 (the game's id leads go to a numbers-only research file). O60 (C++ expected, settled at the blueprint).
- **2026-11-15.** O64 (the privacy sweep only in the owner's private repository; EldenNet's history rewritten
  without it). O58 decided: (b), the live checks prepared now, nothing built.
- **2026-11-15.** O65–O69 put to the owner with proposal 0001 (plugins) and decided the same day, all as
  recommended: EldenNet's own hook library for functions GraceUI does not hook; content plugins in 1.1; both install
  routes; code plugins through a published interface after v1.0; no hook service for plugins at first.
- **2026-11-15.** O70 decided as the owner designed it (code plugins in one cluster outside the game, or detached;
  the plugins-stopped pop-up; library clashes caught by the validator); O71 (the launcher stays as the crash watcher)
  and O72 (a sandbox for plugin hosts, later, as an option) put and decided the same day, as recommended.
- **2026-11-15.** O73 (in-game data for research comes from EldenNet itself, built once Min's engine arrives) and
  O74 (the EldenNet devkit, one reader of the game's data of our own, working only while the game runs and
  shipping nothing of it) put and decided the same day; DataPiler's DP35 makes it the workbench and the replay
  harness, reading the game through the devkit.
- **2026-11-15.** O75 (the devkit works with the game closed too, within safe limits and with a disclosure of safe
  use and of what we condemn), decided by the owner; O76–O79 put with proposal 0002 (the devkit, and EldenNet off
  game). O76–O79 decided the same day: the launcher runs EldenNet's engine off game (O76, not as recommended), all
  settings but a short list change off game (O77), the devkit's browser tools include viewers (O78, not as
  recommended), and the devkit ships as part of EldenNet behind Developer mode (O79).
- **2026-11-15.** The owner supplied Min's engine (WHY§95); O80–O83 (what EldenNet adopts from it, where it runs, Min's
  online service, and how API keys reach it) put with proposal 0003.
- **2026-11-15.** O84 (our own engine, on SkyrimNet's logic and structure, not its prompts; Min's DLL not used), decided
  by the owner; O80–O83 withdrawn. O85 (a follower system) put with proposal 0004, with O46's revised recommendation.
- **2026-11-15.** O86 (spoilers by positive grounding alone, the playthrough state telling each NPC what it knows),
  put and decided the same day, as recommended; O36's guards dropped.
- **2026-11-16.** O46 (the bio in five layers, proposal 0004) and O85 (followers after v1.0) decided, as recommended.
- **2026-11-17 to 2026-11-21.** O92 (R1's naming route), O93 (EldenNet's text at GraceUI's default size), O94 (the talk
  key, one key) and O95 (the first pages' choices) decided; O96 (System One for decisions) and O97 (decisions choose
  the addressee) put to the owner and decided on 2026-11-21; O98 (a home-network model server) put and decided the same day; O99 (the fifth pages slice's readings)
  accepted as written the same day; O100 (where the per-frame reading runs) put and decided the same day, by an
  option of the owner's own: EldenNet's own address library, built by the Lodestar session; O101 to O103 (Lodestar's
  proposal 0005) put to the owner and decided the same day, as recommended; O104 (the fourth pages slice's
  readings) the same day, as built.
- **2026-11-22.** O105 (the fourth read-only round's wide search of the game's memory) put to the owner by Lodestar and
  decided the same day, as recommended; O106 (retire R1) the same day, as recommended; O107 (the lint's list of slurs
  kept hashed) the same day, as recommended; O108 (a game banner while the chat box is open) the same day, as
  recommended.
- **Open.** None.

## O1

**Project name** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Project name. **Options:** Keep "EldenNet" / rename before the first public build.

**Decision.** Keep for development; pick the public name before the v0.6 public test. It must not trade on SkyrimNet's name (SN00 §7) or lean on FromSoftware marks. The `en-` crate prefix keeps a rename cheap.

*Later (2026-11-16):* the public name is EldenNet. Asked again by the roadmap (S7.6.a), the owner answered "EldenNet
is fine". The rule above against trading on SkyrimNet's name or leaning on FromSoftware's marks gives way to that
choice for the name itself. Every page and release still says that EldenNet is its own project, not SkyrimNet, and
that ELDEN RING is FromSoftware's and Bandai Namco's mark, with no affiliation or endorsement. The modules' `en-`
prefix still keeps a rename cheap, should one ever be asked for.

## O2

**Process model** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Process model. **Options:** Monolith / split brain.

**Decision.** Monolith. Revisit only if crash dumps show abort-class faults in core code.

## O3

**Game-access backend** · *2026-11-06 · Decided by the owner: (c)*

**Question.** Game-access backend. **Options:** (a) current fromsoftware-rs after a legal read of its NON-AI licence files; (b) fromsoftware-rs at a pre-2026-10-12 commit (plain MIT/Apache, ≤ `acc9da0`), with the 1.17.2 changes re-derived by us; (c) our own GAL.

**Decision.** (c), own GAL, behind `GameBackend`/`SysLayer`. The seam stays for replay and tests, not for fromsoftware-rs. Recorded in CLAUDE.md. O4 follows from it.

**See also.** O48 (no fromsoftware-rs), the standing ruling behind it.

## O4

**Sources for patterns and offsets** · *2026-11-06 · Decided, following O3*

**Question.** fromsoftware-rs licence path, and sources for patterns and offsets. **Options:** (a) legal read; (b) pre-change code; (c) own code.

**Decision.** (c), own code. Facts from the research are leads only and are confirmed in game or by self-tests. No code or data from fromsoftware-rs or me3 at any commit.

**See also.** O48; O27 is the record behind this clean-room rule.

## O5

**How EldenNet starts** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** How EldenNet starts. **Options:** Own launcher / player-configured me3 native / proxy.

**Decision.** Own launcher as the primary path; me3-native documented for ERSC users; no proxy shipped.

**See also.** O47 (no me3): EldenNet is merely compatible with me3.

## O6

**Save separation** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Save separation. **Options:** None + backups / redirect hook (v1.x) / file swap.

**Decision.** None in v1, with rotating backups and warnings; spike the redirect hook in v1.x.

## O7

**Default LLM provider** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Default LLM provider. **Options:** Cloud budget (own OpenRouter key) / local.

**Decision.** Offer both; suggest cloud under 12 GB of VRAM.

## O8

**Text-to-speech** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** TTS. **Options:** v1 / v1.5.

**Decision.** TTS in v1.5.

## O9

**Typing safety** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Typing safety. **Options:** Gating / opt-in freeze.

**Decision.** Gating only; the freeze becomes a v1.x opt-in after S5.

## O10

**The first content pack** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** First content pack. **Options:** Which personas.

**Decision.** Kalé (pilot), Varré, Patches, Blaidd, Alexander, Boc: early NPCs whose stages are labelled in both flag datasets (ER04 §8). Ranni later, as the spoiler stress test.

**Later changes.** O43, as updated on 2026-11-07, adds our own character profile for every named NPC and every named boss in v1.0, beside these six personas, which keep their stage tracks (§7.8).

## O11

**Gamepad support** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Gamepad support. **Options:** Keyboard only / + Steam keyboard / + intent list.

**Decision.** Keyboard + Steam floating keyboard if S4 passes; intent list in v1.1.

## O12

**Unknown builds** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Unknown builds. **Options:** Banner / opt-in probation.

**Decision.** Banner only.

## O13

**Call-out replies** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Call-out replies. **Options:** On / off / defer.

**Decision.** On, in v0.6.

## O14

**Ambient barks** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Ambient barks. **Options:** Off / sparse / normal.

**Decision.** Sparse.

**Later changes.** Under O31 (pacing only, 2026-11-07) the density became a pacing value: sparse is 2 idle remarks per 60 s window, `pacing.idle_max`'s default (§9.4). O44 (2026-11-07) holds generic NPCs' idle remarks until S8 verifies a sleep or senseless signal for the speaker's kind.

## O15

**The six archetype cards** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Archetype cards. **Options:** Which 6.

**Decision.** Godrick Soldier, Vulgar Militia, Kaiden Sellsword, Raya Lucaria Soldier, Leyndell Soldier, Demi-Human, plus the fallback.

**Later changes.** O43 (2026-11-07) counts the six cards and the fallback as the seven kind profiles.

## O16

**Language** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Language. **Options:** English / follow the game.

**Decision.** English only. Prompts, lines, lint lists and memories are English. Names come from the game's own text tables (§4.5); a game whose text language is not English is O26.

**Later changes.** The sentences after "English only" were added with O26 (2026-11-06), which settles a game whose text language is not English.

## O17

**Content safety** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Content safety. **Options:** Faithful / gentle.

**Decision.** Faithful.

## O18

**The player's name** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Player's name. **Options:** Never / after introduction / always.

**Decision.** After introduction, per persona.

**See also.** O26: a player's name in a non-Latin script never reaches a prompt.

## O19

**Melina, bosses and invaders** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24; updated 2026-11-07*

**Question.** Melina, bosses, invaders. **Options:** Silent / special.

**Decision.** Silent in v1.

**Later changes.** *2026-11-07, by O42 and O43 as first decided:* their own voices stayed out of v1.0's shipped content until v1.1 (O43); O42's combat dialogue applies in their fights to every speaker that has a voice. Under O43 a player's own character profile could give a boss or an invader combat lines in v1 (§7.7), our own boss profiles were to follow in v1.1, and Melina is never bound under any option.

*2026-11-07, by O43 as updated and O45, the same day:* Our own character profiles for every named boss and every named NPC, named invaders among them, ship in v1.0 (O43), so "silent" now covers Melina, who is never bound under any option, and any boss or invader without a profile. A bound boss or invader speaks combat lines in its fights once S3 has recorded its kind (O42), and holds a conversation and keeps memories only where the game lets the Tarnished meet it calm and not hostile (O45); built-in rules (a) and (b) are unchanged, so a bar holder or an invading phantom never converses. A player's own character profile may still give a voice to anyone without one (§7.7).

*2026-11-09, by O63:* Melina is no longer silent: our own character profile binds her, conversable only while the Tarnished rests at a site of grace, once she has met them.

*2026-12-11, by O217:* a boss the game never voices stays silent in its fights for good; one that is otherwise a conscious being may have written lines as memory and story, never voiced.

## O20

**Memories in NG+** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** NG+ memories. **Options:** Hidden / per persona.

**Decision.** Hidden.

## O21

**Telemetry** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Telemetry. **Options:** None / local.

**Decision.** Local only, never uploaded.

## O22

**Distribution** · *2026-11-06 · The design's recommended default, accepted by the owner with O1–O24*

**Question.** Distribution. **Options:** GitHub / Nexus / both.

**Decision.** GitHub as the canonical signed source; Nexus mirror with an AI disclosure.

*Later (2026-12-26), decided by the owner:* GitHub alone, for now; no page on Nexus Mods. In the owner's words: "I don't
plan to publish on nexusmods, will stay on github for now." The AI disclosure stays, on the release's page on GitHub, in
the README and in the menu. The page drafted for the mirror is kept (`docs/ops/mirror-page.md`), and nothing waits for
it.

## O23

**Generated bark pools in v1.0** · *2026-11-06 · Decided by the owner as recommended, with its cut path (process/review.md §4.3, item 10)*

**Question.** Generated bark pools in v1.0. **Options:** Seeds only / seeds + pools.

**Decision.** Seeds + pools, gated by X2 (pools stay off by default if X2 fails). Pools serve variety, not stability. If v0.4 runs late, ship seeds only and move pools to v1.1; requirement 3 is met by seeds alone.

## O24

**Floating bark labels in v1.0** · *2026-11-06 · Decided by the owner as recommended, with its cut path (process/review.md §4.3, item 10)*

**Question.** Floating bark labels in v1.0. **Options:** Feed only / feed + labels.

**Decision.** Feed + labels, labels only once the `camera` group passes. Labels are the one feature that reads game memory every frame (the render feed). If S1 or the soak shows any cost or fault there, ship the feed only.

## O25

**The overlay library: hudhook pinned at 0.9.3** · *2026-11-06 · Decided by the owner*

**Question.** Overlay library. **Options:** hudhook, pinned / a newer hudhook / another hook library / our own DX12 hooks.

**Decision.** hudhook, pinned at exactly 0.9.3 (`=0.9.3`). It is plain MIT, its bundled MinHook is BSD-2, and neither carries an AI clause (checked 2026-11-06). *Rules that follow from the pin (verification pass, 2026-11-06):* only its `dx12` feature is built (`default-features = false`), so its other renderers and its process injector (`inject`) never enter our DLL. `en-overlay` takes `imgui` (0.12) only through the re-export `hudhook::imgui`, MinHook only through hudhook's own FFI module `hudhook::mh`, and `windows` at hudhook's version (0.62), so it adds no copy of its own. hudhook's eject path is never called, because it uninitialises the shared MinHook (R12). `THIRD_PARTY.md` reproduces the notice of every licence file found in a linked dependency's source, among them hudhook's MIT, the BSD-2 notices of MinHook and HDE (`vendor/minhook/LICENSE.txt`) and Dear ImGui's MIT (inside `imgui-sys`); the `licence-files` CI stage fails without them (ARCH §12.1). Any change of version needs the owner's approval and a fresh read of its licence files (ARCH §12.1).

**Recorded in.** CLAUDE.md, Owner decisions ("hudhook pinned at exactly 0.9.3"). GraceUI's G10 keeps the one overlay, and every rule here, in EldenNet.

**Later changes.** 2026-11-08: by GraceUI's G15 (a), decided by the owner, the one overlay moves into GraceUI so that any mod can use GraceUI without EldenNet; the pin and every rule here move with it, unchanged, and EldenNet draws its surfaces through GraceUI and links no hook library. The designs are folded in roadmap S7.8.c (GraceUI's proposal 0001). 2026-11-15: folded (S7.8.c); GraceUI's DESIGN §2 and its invariants 15 to 18 hold the host, and EldenNet's ARCH and DESIGN its side (GraceUI's eldennet-changes §11). 2026-11-16: the owner chose the C++ overlay that replaces hudhook (roadmap S8.1.e, as O60 foresaw): Dear ImGui 1.93.0 (MIT) with its own DX12 and Win32 backends, hooked with MinHook 1.3.4 (BSD-2, with its Hacker Disassembler Engine, also BSD-2), both pinned, in GraceUI's host; their licence files, read the same day, carry no AI clause. Owner's words: "Dear ImGui + MinHook (Recommended)". The rules carry over: GraceUI's host alone holds the hooks, MinHook and Dear ImGui's renderer backends; it never unhooks or unloads while the game runs; a consumer may use Dear ImGui's core with no backend; and a version changes only with the owner's approval, after its licence files are read again. hudhook's own rules (the `dx12` feature, `hudhook::imgui`, `hudhook::mh`, its eject path) lapse with it.

## O26

**Game text in another language** · *2026-11-06 · Decided by the owner as recommended*

**Question.** Game text in another language. **Options:** (a) treat a non-English text language as if the `text` group were off; (b) also read English names from the install's own English text, if S2 finds it there; (c) follow the game's language.

**Decision.** (a) in v1, (b) in v1.1 if S2 confirms it. Under (a) the capability matrix applies (§4.4: persona fallback names, card `label_fallback`), so no NPC, card or place name in a prompt comes from non-English text, and the wizard says that English game text gives the full experience. Every option needs S2 to find where the game holds its active text language, and (b) also needs it to find whether the install carries English text; if S2 finds no language field, the wizard asks the player to confirm that the game text is English, and EldenNet otherwise runs as if `text` were off. The S2 row in §16.1 carries that scope. A player's name in a non-Latin script never reaches a prompt or the overlay: `PlayerSaid` is `SafeText` (ARCH R13), whose whitelist keeps Latin letters only (NPC §8.2 step 6), and MEM §3.6 step 2 applies the same whitelist to `told_name`, so such a player stays unnamed to every persona, as before an introduction (O18).

**Amends.** O16: settles a game whose text language is not English.

**Later changes.** 2026-12-22 (WHY§1585): on screen, a name in a script EldenNet's faces lack gives way to its English one, so
an install in Russian, Japanese or Arabic reads well. In a language of Latin letters the names on screen are still the
game's own, since nothing yet tells EldenNet the language; the prompts were always English. Steam's app manifest names
the language the game was installed in, and is the likely source.

## O27

**A derivation note per pattern** · *2026-11-06 · Decided by the owner as recommended*

**Question.** Pattern derivation log. **Options:** None / a short note per pattern.

**Decision.** A short note per pattern (what was searched for, in which build, the evidence file), reviewed with each `gal/` change. It is the record behind O4's clean-room rule, which CI cannot fully check because `provenance` is self-declared (ARCH §6.3).

**See also.** O4 and O48, whose clean-room rule this note records.

## O28

**World news raised unprompted** · *2026-11-06 · Decided by the owner; updated 2026-11-07 by O30, O31 and O39*

**Question.** Do personas raise new world news unprompted? **Options:** (a) only when the talk turns to it; (b) once, in the first conversation after the news reaches them, if they have met the Tarnished before in this journey (the cue rides on the since-line), and only for news that touches their own affairs (a stage's `knows`, or a tie with its own certainty); (c) whenever it is new to them.

**Decision.** Yes, but only when a reaction prompts it, never every time. The event reaction system is Augur (§6). W1 keeps world state out of its rules, so the conversation subscriber computes the reaction from what Augur, the flags, the world view and the journal have recorded, with no new event kind, thread or LLM call (MEM §12.13). A persona raises news unasked only in a conversation the player opened, once it and the Tarnished have met before in this journey, and only when a recorded reaction fires (which reactions: O30). Then one cue line in block 7 tells it that the item is on its mind, for the first reply only, and the model may still let it be. There is at most one cue per conversation, and each item is cued at most once per persona per journey. Uncued, world-frame item 9 says to wait for the talk to turn to the news. Greeting the Tarnished with news on approach stays out of v1 (§8.7) as a later option (§1.2, §13). C14 measures both sides: a cued item raised on ≥ 50% of cued controls, and any news on ≤ 10% of uncued controls after `fresh`.

**Owner's words.** "yes, but it shouldn't be 100% of the time, rather a reaction that prompts it. Do we have an event reaction system? When should the NPC bring up news unprompted?"

**Follows from.** O51 (quest and world awareness).

**Later changes.** *2026-11-07, by O31 and O39:* the count limits are gone (one cue per conversation, the first reply only, each item once per persona per journey), and news may be raised in a line the persona starts itself, not only in a conversation the player opened (O30 as re-scoped). At most one cue line renders per reply, a cue's repetition follows the `news` reaction type's cooldown (a player setting, per persona and item), and a cue may also ride on the persona's own greeting, so news on approach is no longer a later option. Uncued, world-frame item 9 now lets the talk turn to the news, where it said to wait for it.

*2026-11-07, by O30:* the `news` cooldown defaults to 60 s of play per persona and item (3 h before).

## O29

**Testing as soon as it makes sense: C14 gates** · *2026-11-06 · Decided by the owner*

**Question.** Does C14 (world awareness) gate releases? **Options:** (a) report only; (b) gate from v0.5; (c) report in v0.5, gate at v1.0.

**Decision.** C14 gates, and every check runs as soon as it makes sense. The rule is in §14 (Schedule, Judge check), and §16.3 applies it to every criterion, test family and spike. Deterministic, measured and zero-tolerance checks gate from the increment their subject ships in; judged rates gate there too, once the judge check passes in that increment. C14 runs on Kalé from v0.2 (its ken-locked side at once, its judged rates after the v0.2 judge check), adds the since-line, claim and cue probes at v0.3, and runs on all six personas from v0.5. Targets are unchanged.

**Owner's words.** "yes we should test everything asap that makes sense."

**Follows from.** O51 (quest and world awareness): C14 is its criterion.

## O30

**Which reactions raise news** · *2026-11-07 · Decided by the owner*

**Question.** Which reactions, besides quest business (O32), let a persona raise news unasked, in a reply or in a line it starts itself? **Options:** (a) own stake only: news new since the last meeting that touches the persona's own affairs (its stage `knows` it, or an active tie with its own certainty covers it); (b) three reactions, chosen per persona by a code-only field `awareness.news = close | plain | eager` (default `plain`): own stake for every persona; the Tarnished's part (the persona holds a proved `slew:<boss>` claim for the item's boss) for `plain` and `eager`; local talk (news new since the last conversation that recorded what the persona knew, from its own ground, with that conversation at most 6 h of play ago) for `eager` only; (c) as (b) without the field: all three for every persona; (d) as (b), plus reactions that need a record v1 does not keep: the Tarnished asked after the item at an earlier meeting (a new fact), a fight at the persona's side against the item's boss (once boss bars map to catalogue aliases), keepsakes matched to an item by their words.

*The question as first put (2026-11-06), with O28, was "Which reactions let a persona raise news unprompted?" It was re-scoped on 2026-11-07, before the owner's answer, to cover lines a persona starts itself as well as replies (O39). Until the answer the design carried (b), the recommendation, as O30's default.*

**Decision.** (b), with the news cooldown at 60 s of play per persona and item instead of 3 h. Kalé and Alexander are `eager`, Boc `close`, and Blaidd, Varré, Patches and the Lantern-Keeper `plain` (MEM §12.13). `reactions.news.cooldown_s` defaults to 60 (bounds 0–21,600, a player setting), and nothing else limits repetition (O31): at most one cue line renders per reply, so an item may be cued again in the same conversation once 60 s have passed; the earlier mention stays in the history, and the model decides. C14's uncued rate and its human sample watch for recital (K19). The owner's other two points are recorded here: autonomy lines may turn to what an NPC likes to talk about, one of its profile's `subjects` (§9.8, §7.7); and a director that breaks a silence by handing an NPC within range a subject is a later seam (§13), with nothing built in v1. Revisit after the first cued-raise report.

**Owner's words.** "approved, no need to be 3 hours cooldown (60 sec is enough), and we can give autonomy to NPCs to talk about what they like in general. In time, we can implement something like SN's Gamemaster, to prompt a random NPC within range with a subject to talk about to break silence."

**Follows from.** O28. **Amends.** O28: its news cooldown is 60 s instead of 3 h. O37: autonomy lines may turn to an NPC's own subjects.

## O31

**Pacing only, no count limits** · *2026-11-07 · Decided by the owner*

**Question.** Do NPCs' unprompted lines have count limits? **Options:** (a) count limits as designed: bark probabilities, once per spawn or per engagement, the squad's first line only, one reaction cue per conversation and each item once per persona per journey; (b) pacing only: a minimum time between lines, a cap within a time window and a cooldown per event type, all player settings.

**Decision.** (b), pacing only. Every count limit goes (NPC §9.1, MEM §12.13). The three rules are a gap (2.5 s between any two lines, 8 s between two lines of one fighting group), a window per scheduler class (6 fight lines, 2 idle remarks and 4 talk lines per 60 s) and a cooldown per event type, keyed by its scope (per speaker, per squad, per persona and item, and so on; §9.4). Replies are outside pacing. A live call reserves its window slot, so model calls never exceed what pacing can show. Context gates are not count limits and stay. O28's count limits are superseded.

**Owner's words.** "I would not restrict how many times an NPC can speak up or react. The only type of restriction I want for now is pacing of dialogue (time between dialogue lines, time window (how many times can NPCs speak within a time window), cooldown per event type)."

**Amends.** O28: its count limits are superseded. O14: "sparse" becomes a pacing value (`pacing.idle_max`).

## O32

**Speaking up for quest business** · *2026-11-07 · Decided by the owner*

**Question.** When does a named NPC speak to the Tarnished unasked? **Options:** (a) never: v1 as designed, with no autonomous greetings; (b) when it has quest business for the Tarnished, the Tarnished is within range, and it is alive and conscious.

**Decision.** (b), widened by O39. The motive is computed from recorded state: an authored stage field, `beckon`, set only where S6 shows that the stage waits on a talk, and no native talk with the persona since the stage became active (`StageChanged` and `NativeTalkEnded`, or the game's own conversation-played flag). The range is `range.talk_m` (8 m by default). Conscious comes from an authored per-stage `state` until S8 verifies a runtime signal; unknown fails closed. The line is one live line in the persona's voice, with an authored seed as its fallback, shown only once S3 has validated the talk observer and never over native talk or a native approach line. EldenNet stays read-only: the line draws the Tarnished in, and the stage moves only through the game's own talk (§8.9; MEM §12.14).

*Note (2026-12-26).* The range is 25 m by default, bounds 3 to 30 m, and it is the distance the line is heard from too,
as well as the one from which the character hears the Tarnished (WHY§1988). In the owner's words, after play: "often
NPCs try to talk to me (I can see it on proxy dashboard) and the request arrives but I hear nothing in game until I am
close enough. so you need to look at from how far NPCs can notice and interact, and ensure that range is allowed for
processing so the player can hear."

**Owner's words.** "I think the NPCs should want to speak when: they have a quest for the player (either a new one or a new quest stage that requires the player to speak with the NPC to progress), the player is within range (this should also be a setting added now, so NPCs don't trey to talk when player is too far away), the NPC is alive and conscious (not asleep or knocked out)."

**Later changes.** O39 (2026-11-07) widens it: every motive, a greeting included, may start a line, limited only by pacing and allowances. *2026-12-24, by the Engine session (WHY§1721):* "never over a native approach line" is kept by watching. The game is given 5 s beside the character, or its own line to its end, and only then does ours show; until then no stage without a recording could speak at all. S3 comes first, as before.

## O33

**Reaction settings for the player** · *2026-11-07 · Decided by the owner*

**Question.** What can the player set about NPC reactions? **Options:** (a) the per-feature switches and bark density only; (b) per event type, whether NPCs react and its cooldown, plus the range, the pacing values, NPC-to-NPC reactions and self-awareness.

**Decision.** (b). Every motive is a reaction type with `on` and `cooldown_s` in `settings.toml` `[reactions]`, except autonomy, which `autonomy.enabled` and `autonomy.period_s` switch and time (ARCH §11.5; the catalogue in NPC §9.1). The keys ship with each feature, the F10 pages at v0.6. Safety and spoiler layers and the context gates stay non-disableable (ARCH §11.6).

**Owner's words.** "we should add settings for the player to set event types reactions and cooldowns. I think there should be also a setting for NPCs to be able to react to each others dialogue lines and to be aware of their own dialogue (and state)."

**See also.** O34 and O35, the two settings the owner's words name.

## O34

**NPCs reacting to each other's lines** · *2026-11-07 · Decided by the owner*

**Question.** May NPCs react to each other's lines? **Options:** (a) no: NPC-to-NPC talk deferred, as designed; (b) yes, as a setting.

**Decision.** (b), a setting, on by default. Every shown line is an audience-tagged `NpcSaid` event. Its addressee, or else the nearest listener on the speaker's side (on either side in a fight), may answer: generics from response pools keyed to the line they answer, personas with one live line outside a fight. A heard line lives 6 s, less than the 20 s answer cooldown, so exchanges end without a count, and a heard line never spreads news (NPC §9.8; MEM §1.4).

**Owner's words.** "a setting for NPCs to be able to react to each others dialogue lines".

## O35

**NPCs aware of their own lines and state** · *2026-11-07 · Decided by the owner*

**Question.** Are NPCs aware of their own dialogue and state? **Options:** (a) only through a conversation's history; (b) yes, as a setting.

**Decision.** (b), a setting, on by default. A persona's own unprompted lines enter its prompt and its memory; a generic keeps a short ring of its own lines; a "you, now" line gives its wounds, whether it is fighting, and its status effects. Native lines it spoke stay the `NativeLineHeard` seam until S10 (MEM §1.4, §2.6; NPC §7.3).

**Owner's words.** "to be aware of their own dialogue (and state)".

## O36

**Positive grounding instead of forbid lists** · *2026-11-07 · Decided by the owner*

**Question.** How does the prompt keep the model inside what has happened? **Options:** (a) negative prompting, as designed: world-frame item 9's "no word has reached you" and block 7's "Not yours to know" forbid list; (b) positive grounding: tell the model exactly what stage the NPC is at, where related quests stand and the world's stage, and to speak from these facts.

**Decision.** (b); the best solution is left to the design. Block 5b becomes "As things stand now", in three parts (the persona's own road, the affairs tied to it, the land); world-frame items 4 and 9 say to speak from that moment; the forbid line leaves the prompt, and `forbid` becomes code-only data for the evals; a persona's secrets sit in its private self as positive facts. The deterministic guards stay and gain tells; C9 gains a judged part; a fallback ladder is ready if positive grounding alone fails (§10.4; MEM §7, §12.6).

**Owner's words.** "I would like to minimize or avoid negative prompting, perhaps it would be a better approach to allow the framework to see stages and tell the model exactly what stage the NPC itself is in, what related quests are staged at, and the world stage, and then instruct the model to relate to these facts and be aware (otherwise I leave best solution to you)."

**Follows from.** O51: the stages it tells the model about are quest and world awareness's.

**Amends.** The prompt as designed: block 7's "Not yours to know" forbid list and world-frame item 9's "no word has reached you" leave the prompt.

*Later (2026-11-15):* simplified by O86. Positive grounding from the playthrough state is the one mechanism; the
deterministic guards, tells, the output lock and the fallback ladder are dropped.

## O37

**Autonomy** · *2026-11-07 · Decided by the owner*

**Question.** May NPCs be prompted to speak on their own, on a timer? **Options:** (a) no; (b) yes: an NPC within range is prompted every period, a setting.

**Decision.** (b). `autonomy.period_s` is 120 s by default. An NPC is prompted only when pacing would let a line through at that moment, and a call reserves its slot even when the answer is silence, so own-initiative calls stay within the talk window: at most 240 an hour at the defaults, about $0.05 an hour at worst on the cloud-budget preset. Personas use their own prompt; generics use `bark_live` with their card. The wizard's free-model presets turn autonomy off (§9.8).

**Owner's words.** "we could also add autonomous NPC behaviour (Autonomy?) so NPC could be prompted every X period (a setting) within range to speak."

**Later changes.** O30 (2026-11-07): autonomy lines may turn to what an NPC likes to talk about, one of its profile's `subjects` (§9.8, §7.7); a director that breaks a silence is a later seam (§13).

## O38

**NPC types and allowances** · *2026-11-07 · Decided by the owner*

**Question.** What can the player set per kind of NPC? **Options:** (a) the per-feature switches only; (b) a page of every NPC type, labelled and tagged, with what each type may do, and a slot of its own for each named NPC.

**Decision.** (b). Types and tags come from our own content file, `identity/types.toml`; each tag rests on a GAL signal that is a lead until its spike passes, and display names come from the player's install at runtime. Allowances cover dialogue (off silences the type entirely, chat and call-out replies included, and so TTS), TTS (in effect from v1.5), greetings, NPC-to-NPC exchanges, autonomy, reactions per event type, combat lines, boss-fight lines, status reactions, news and quest business, self- and status awareness, and actions and gestures as later-version seams (O41). Allowances only narrow: they never give a voice to a type without one, and the safety and spoiler layers stay (§7.6; NPC §1.4).

**Owner's words.** "settings what type of NPC exist and what they are allowed to do, this page would list all types of NPC properly labelled/taged (by race, boss type, etc.) and the user could adjust what each of these NPCs are allowed to do (TTS voice, dialogues (text, if off then that disables TTS as well), actions (including gestures), etc.), special NPCs with names get their own slot, since they are special."

**See also.** O41 (actions and gestures as later-version seams); GraceUI's G5 lists every type from the start.

## O39

**Greetings, to the Tarnished and between NPCs** · *2026-11-07 · Decided by the owner*

**Question.** May NPCs greet the Tarnished or each other to start a dialogue? **Options:** (a) only for quest business (O32); (b) yes, limited only by pacing and allowances.

**Decision.** (b). One model covers every line an NPC starts: each has a motive (a greeting, quest business, news, an event or status reaction, an NPC-to-NPC answer, an autonomy tick); each motive is an event type with its setting and cooldown; allowances say who may act on it; pacing is the only limit; context gates stay. In v1 only personas greet the Tarnished, because every shipped card is hostile; NPCs greet each other within the Tarnished's hearing and may hold short exchanges. This replaces §8.7's former rule of no autonomous greetings (§8.9, §9.7).

**Owner's words.** "and yes NPC should be allowed to greet the player or other NPC to initiate dialogue (only restricted by dialogue pacing, and NPC allowances (what the NPC type is allowed to do)."

**Amends.** O32: widened from quest business to every motive. O28: a news cue may ride on a greeting. §8.7's former rule of no autonomous greetings is replaced.

## O40

**Status effect awareness** · *2026-11-07 · Decided by the owner*

**Question.** Do NPCs know about status effects? **Options:** (a) no; (b) yes: their own and each other's, and they can react.

**Decision.** (b). Seven statuses of our own (frostbite, poison, rot, sleep, hemorrhage, madness, death blight) become event types, each live only once the new spike S8 verifies how the game shows it; until then nothing fires (fail closed). The sleep signal also feeds "conscious". Reactions are spoken only in v1 (O41): a warning, a plea for help, fear or a remark, in words (§9.9; ARCH §6.7).

**Owner's words.** "Can you also add status effect awareness as well? so that NPCs would be aware when they are frozen, bleeding, poisoned, etc. (and would also see each other's status effects and could react (e.g. warn each other, maybe ask for heal, be scared and try to flee, etc.)."

**See also.** O41 (reactions are spoken only) and O44 (calm status lines wait for S8).

## O41

**No actions in v1** · *2026-11-07 · Decided by the owner*

**Question.** Do NPCs act (gestures, fleeing, healing) in v1? **Options:** (a) keep v1 dialogue-only and read-only, with actions in a later version through the seams; (b) gestures only in v1, which needs an animation request, a game call R2 forbids; (c) full actions in v1, with game writes and calls, so R2, R12 and the read-only promise go.

**Decision.** (a). The action and gesture allowances appear on the NPC-type page as seams marked "later version"; status reactions are spoken only; fleeing, healing and gestures come with actions in a later version through the existing seams (§13). R2, the `actions` feature refused in release CI and "no NPC actions beyond dialogue" all stay true.

**Owner's words.** "yes let's go with your recommendation and keep v1 dialogue based and no actions added yet."

## O42

**Combat dialogue for every combatant** · *2026-11-07 · Decided by the owner*

**Question.** Do NPCs speak in fights, boss fights included? **Options:** (a) generic barks against the Tarnished only, none in boss fights, as designed; (b) lines during boss fights as a per-type allowance, off by default; (c) combat dialogue for any NPC engaged in combat, with the Tarnished or with each other, boss fights included, on by default.

**Decision.** (c). The combat motives cover every combatant: engagement and blows between any two actors, either side speaking, and nearby NPCs able to answer. Named NPCs speak combat lines in their own voice from seeds and pools, never live, because a combat line is worth showing only within 1.2–3 s. Lines during boss fights are an allowance, on by default for every type. A combat line fires only when its NPC is not speaking scripted dialogue, read per NPC kind from S3's talk observer and the `NativeLineHeard` seam; a kind not yet verified is held (fail closed), so the default takes effect kind by kind, and kinds with no scripted combat lines need no detector. A line never covers a scripted line or a banner (§9.2, §9.10).

**Owner's words.** "agreed, and yes I want combat dialogue, not only for bosses but any NPCs the are engaged in combat (with player or each other)." and "yes, combat dialogue should be on by default, and should only fire when the NPC isn't speaking scripted dialogue".

**Amends.** The design's generic barks against the Tarnished only, with none in boss fights; O19: combat dialogue applies in their fights to every speaker that has a voice.

**Note (2026-12-11), by O217.** For bosses, "every combatant" means every boss the game voices: a boss with no voice
sample speaks no combat line.

## O43

**Character profiles, and the full roster** · *2026-11-07 · Decided by the owner; updated by the owner the same day (the roster)*

**Question.** Character profiles: how does the player instruct one NPC, bosses included, and when do bosses, invaders and other named NPCs get voices of their own? **Options:** (a) the profile system in v1: profiles at three depths (kind profiles, the archetype cards; character profiles, new, for one NPC such as a boss or an invader; personas), each NPC bound only through verified keys; the player's own instructions on any profile, and character profiles of their own for any named NPC, boss or invader they have met (generic NPCs take the player's instructions per kind, through their card's layer), stored locally, validated and never shipped, written in an editor with an optional "draft with AI" helper whose drafts they review; v1.0 ships the six personas and the seven kind profiles (the six cards and the fallback), and our own boss profiles follow in v1.1, each after S3 has recorded that boss and a spoiler review; (b) as (a), with our own profiles for the main bosses in v1.0; (c) profiles for personas and kinds only in v1: the player's instructions on them and no character tier, so bosses, invaders and other named NPCs stay without a voice in v1.

*The question as first put (2026-11-07, with O31–O42) was "Do bosses, invaders and creatures get voices of their own?" Options: (a) not in v1: types with no persona or card (bosses, invaders, creatures, spirit summons, nomadic merchants, uncurated named NPCs) are listed with their allowances at the shipped defaults and marked "no lines in this version"; O42 applies in their fights to every speaker with a voice; boss and invader cards follow in v1.1, each after S3 has recorded its scripted lines; (b) cards for the main bosses in v1.0, in our own words: about one card per boss kind, S3 per boss before its lines play, a spoiler review of each card, and O19 reversed for them; (c) as (b), plus creature cards whose lines are sounds told in words. Recommended then: (a), not in v1. It was re-put in the form above after the owner asked for character profiles (their words below).*

**Decision.** (a). The design carries it (§7.7; NPC §4.5–§4.8). The answer to the owner's question (below) is the profile system of §7.7. A binding is made from what the GAL identifies (an NpcParam row with its name id, an entity id, or a live boss bar's name id), each a lead until S1, S2 or the player's own sighting verifies it, and nothing speaks on an unverified binding; display names come from the player's install at runtime and never ship. Under every option: conversation and memory stay the persona's (a character speaks combat lines from seeds and pools, never live, and, when not hostile, greetings, idle remarks, exchanges, autonomy and call-out replies); a bound boss or invader speaks combat lines only, and only once S3 has recorded its kind (O42), so a player's profile for a kind not yet recorded is saved but held, and the editor says so; shipped profiles pass a spoiler review and the lints, while a player's own profile is theirs (its spoiler checks never block and never point at a term, and the output guards still hold); Melina is never bound (O19). (b) puts a spoiler review and an S3 record per boss on v1.0's critical path, and most of those lines would be held until S3 anyway; (c) leaves the owner's request for bosses unmet in v1.

**Owner's words.** "approved", in answer to the recommendation "build the profile system and editor into v1. v1.0 ships with the six personas and the kind profiles, and you can add your own for anyone right away. Our own boss profiles follow in v1.1, after each boss's spoiler review." Before that, the owner had asked (2026-11-07): "how will you establish that? will you implement character profiles so that we can instruct per NPC (including bosses)?"

**Amends.** O19: Melina is never bound. O15: the six cards and the fallback are the seven kind profiles.

**Later changes.** *2026-11-07, updated by the owner, answering GraceUI's roster questions.* The owner's words: "we should ship character bios for every named NPCs and bosses with names. These are just for important NPC who can have unique charbio. What stage the game is at is irrelevant, this is just so that we ship charbio, an entity for every named NPC which can give them a personality when requested." and "The character bios are shipped full roster from beginning, for stages we will ship a separate feature the Playthrough page." So v1.0 ships our own character profile, holding a bio, for every named NPC and every named boss, beside the six personas and the seven kind profiles; boss profiles no longer wait for v1.1. A bio is general and stage-independent: personality, manner, voice and what the NPC is on a first meeting, in our own words, reviewed for spoilers like shipped content, and nothing about where its story stands; stages stay the personas' (§10.6) and GraceUI's Characters › Playthrough page. Still decided: the three depths, bindings through verified keys only (nothing speaks on an unverified one), the player's layer and own profiles, the editor and the draft helper, S3's record before a boss's lines play, the spoiler review and lints, and Melina never bound. Superseded by O45: conversation and memory are no longer the persona's alone. The bio's structure and the roster's exact scope are O46 (§7.8).

## O44

**Calm lines wait for a verified sleep signal** · *2026-11-07 · Decided by the owner as recommended*

**Question.** May generic NPCs speak calm lines before a sleep signal is verified? **Options:** (a) no: every generic calm line (idle remarks, greetings, exchanges, autonomy) waits for S8 to verify a sleep or senseless signal, as the "alive and conscious" rule asks; combat lines are unaffected before S8: an engaged NPC is almost always awake, and one put to sleep mid-fight is silenced once S8's sleep signal is live; (b) ship idle remarks as O14 decided, without the check, and hold only the new calm motives until S8; (c) treat generics as awake until S8, for every calm line.

**Decision.** (a), as recommended. Every calm line of a card or a character profile (idle remarks, greetings, exchanges outside a fight, autonomy, calm status lines) waits until S8 verifies the sleep or senseless signal for the speaker's kind, and then plays only while the signal reads awake; a character profile counts as generic here, because it has no authored state (§7.7). Combat lines are unaffected, and call-out replies follow §9.6's gates. A soldier asleep by a fire who remarks on the weather would break the owner's rule in plain view. S8 runs on v0.1's recordings, so it very likely lands before v0.4 ships barks; if it fails, the owner may choose (b) then, and v0.4 ships combat lines either way (§9.4, §16.2).

**Owner's words.** "yes", given to the recommendation.

**Amends.** O14: idle remarks wait for S8, like every other calm line.

## O45

**Free conversation and memories for every profiled NPC** · *2026-11-07 · Decided by the owner*

**Question.** Which NPCs hold a free conversation and keep memories in v1.0, and how does the framework find a speaker's data? **Options:** (a) personas only, as designed: a character profile gives short lines, never converses and remembers nothing; (b) every NPC with a profile: named NPCs and named bosses converse and remember, of the Tarnished and of each other, and the framework matches each speaker by ID to its data.

**Decision.** (b). So in v1.0 every named NPC and named boss with a profile can hold a free conversation and keeps memories, of the Tarnished and of other NPCs, made through interactions; events trigger NPCs to talk (Augur, §6); the framework identifies the speaker and matches it by ID to its profile, memories and related data in EldenNet's database (§7.8); the roster's profiles are generated after a game scan and research, which wait for Min's engine blueprint and for the bio's structure (O46). The conversable and safe-context predicates, built-in rules (a) and (b), the context gates, pacing, allowances and the spoiler layers still apply, so a boss or an invader converses only where the game lets the Tarnished meet it calm and not hostile, and most will speak only combat lines in practice. Drafts are generated from our own research notes, never from game text, and every field is reviewed by hand before it ships. Memory, prompts and context are designed here at the level of principle; what Min's blueprint may replace is listed in §7.8 and designed once the owner decides what EldenNet adopts.

**Owner's words.** "We will scan the game and research every applicable NPCs, then we will generate a profile for them. However that will be done after Min supplies the blueprint for his engine, and also once we are settled about the structure of the character biography that every NPC will use. The AI framework will identify the NPC that is selected to speak, then match it by ID with its character profile, memories, and anything else that is related to that NPC from AI framework database. We will need to ship these character profiles with 1.0, and a working memory and event system (events that will trigger the NPCs to talk and memories they make with the player or other NPCs via interactions). So yes 1.0 will give NPCs free conversation with memories."

**Waits for.** Min's engine blueprint (O53) and the bio's structure (O46).

**Amends.** O43: conversation and memory are no longer the persona's alone. O19: a bound boss or invader converses only where the game lets the Tarnished meet it calm and not hostile.

## O46

**The character bio's structure and the v1.0 roster** · *Open since 2026-11-07 · Decided by the owner 2026-11-16, as revised and recommended*

**Question.** What is the structure of the character bio that every named NPC's profile uses, and which NPCs does the v1.0 roster cover? **Options:** (a) **One bio for every named NPC**: the fields in the recommendation, shared by the six personas (their files need no change, since the bio takes the persona schema's names where it has the field) and by every other named NPC and named boss, with a persona's stage track as an optional part that only an NPC with an S6-verified flag block has; (b) two schemas: NPC §4.5's character profile grown with conversation fields, and personas unchanged; (c) a minimal bio (who, manner, cadence and a first-meeting line), with conversation built from it alone.

**Recommendation.** (a), with the base game's roster in v1.0 and the DLC's in v1.1. *Fields and caps* (§7.8): the index (`identity/characters.toml`, code only): `id` (slug ≤ 32, the one key every store uses), `kind` (`named`, `merchant`, `boss`, `invader`; `boss` only for a boss the game never shows calm before its fight, the entries GraceUI tags "Boss" (GraceUI D67); an NPC the game can show calm keeps its calm kind across all its forms), `content` (`base` or `dlc`), `bindings` (an NpcParam row with its `expect_name_id` and `form`; a non-zero entity id; a boss bar's `name_id` with `expect_param`, valid only while that bar shows), each with `verified`; *public* (others' prompts and GraceUI's roster; the Stranger Test at the opening state): `brief` ≤ 24 chars, `public.summary` ≤ 60 words (what a first meeting shows), `public.appearance` ≤ 40 words, `display_name_fallback` ≤ 32 chars (shown only when the install shows no name); *self* (its own prompts only): `identity` ≤ 40 words (required in a roster bio that speaks; a persona's comes from its stages, NPC §2.7), `private.personality` ≤ 80 words, `private.honesty` (truthful, guarded or liar, with ≤ 25 words), `pronouns`; *voice*: `register`, `voice.cadence` ≤ 60 words, `voice.diction` ≤ 40 words, `address_forms` ≤ 3, `reply_words_max` 10–60, `words_max` 6–12, `deflections` 3–5 of ≤ 20 words; *knowledge*: `allegiance` and `home` (≤ 20 words each), `awareness.home` ≤ 3 regions, `knows` ≤ 6 facts true at every state, `knows_when` ≤ 6 entries gated by verified flags, `lexicon` ≤ 8, `subjects` 3–8 (also shown in GraceUI's roster, so held to the Stranger Test at the opening state, PL11), `awareness.news` (`close`, `plain` or `eager`; code only); *lines*: `speech`, `replies`, `ambient`, `base`, seeds (3 per key its kind uses); `instructions`, empty when shipped (the player's layer); *provenance* (code only): `drafted` (`hand` or `assisted`) and `review`. A file stays ≤ 16 KB and renders within the existing block caps. *Never holds:* a stage, fate, later form or reveal; a step or relation the story discloses later; vanilla lines or a close paraphrase of them; its own name in a prompt-facing field (`display_name_fallback`, NPC §3.1, is shown only when the install shows no name, and otherwise fills only NPC §2.7's default self-knowledge line, which a roster bio never uses, since a roster bio that speaks requires its `identity`: a persona's is its pre-reveal name, as today; a roster bio's is our own first-meeting label, such as "the hooded smith", or is left unset, since display names never ship, O43); flags, numbers or aliases in prose; directions or feelings for the model; the word "quest" in any prompt-facing field. *Binding by ID:* a live NPC reaches its bio only through a verified key (§7.2 step 2), and the bio's `id` keys its allowance slot, its journal, facts and claims, its seeds and pools and its roster entry; one id covers every form and reveal row; names never key anything. *The v1.0 roster:* every named NPC (a personal name on its NpcName row: questline characters, services, named merchants and named invaders) and every boss whose bar shows one individual's name, in the base game, about 140 profiles with the six personas; Melina and the mount excepted (O19, rule (f)); a named boss of a voiceless kind (§7.1 F) gets a short silent bio (public fields only), so it is listed and described and never speaks; bosses whose bar shows a kind's name, and nomadic merchants, get no bio and stay mute unless a profile binds them (§7.1). *Why:* one loader, lint set and editor form, and one target for the generator and for whatever Min's blueprint maps; a persona adds its stage track, which needs S6 per NPC, and the fields tied to its story that a bio never holds (NPC §3.1: `private.background`, `private.goals`, `private.relationships`, `knowledge.*`, `awareness.tie`). The DLC waits because its flag research is pre-DLC, verifying its bindings needs saves inside it, and players without it gain nothing; its bios may land earlier if their bindings verify in time. (b) keeps two schemas for one job; (c) is too thin for a free conversation.

**Follows from.** O43 as updated and O45. The owner wants it settled before the profiles are generated (O45).

*Later (2026-11-15):* the owner shared two of SkyrimNet's own bio files (WHY§96) and, asked whether to adopt its ten
parts made spoiler-safe, answered: "We can take ideas from it, but we should think about what fits Elden Ring, and
possibly a follower system where these blocks matter more (e.g. skills may not be important until they actually join
the player)." A revised recommendation, five layers (first meeting, revealed, companion, lived, the Tarnished's own),
is in [proposal 0004](proposals/0004-character-bio.md); the follower system is put as O85.

**Decision.** (a) as revised in [proposal 0004](proposals/0004-character-bio.md), with its §8: one bio for every named NPC,
in five layers. *First meeting* (every NPC that speaks): what anyone sees (`summary`, `appearance`, `role`), its own
self (`personality`, `honesty`, `claims` with the cover story and its deflections, `seeks`, the `ties` it names at a
first meeting), its voice (NPC §3.1's voice fields), what makes it speak (`subjects`, `stirs`) and what it knows at
every state. *Revealed*: later truths behind story stages verified in game, as `knows_when` entries or a persona's
stage track, never written before they happen. *Companion*: `skills` and `beside`, for when it fights beside or travels
with the Tarnished, used in v1.0 by the game's own summons. *Lived*: what has passed between it and the Tarnished and
other NPCs, per journey, changed only as its memories justify. *The Tarnished's own*: an optional bio the player
writes, seen parts only. A speaking NPC's first-meeting layer is about 450 to 550 words of prose; spoilers are kept by
grounding alone (O86). The roster: the base game's in v1.0 and the expansion's in v1.1, as before.

**Owner's words.** "O46 and O85 as recommended".

*Later (2026-11-16):* a correction of proposal 0004 §4's table, which summarised bosses too broadly. As O46's own
recommendation, O42 and DESIGN §9.10 have it: a named boss never met calm holds the seen fields and never
converses; one of a voiceless kind never speaks; one of a speaking kind keeps its combat lines.

## O47

**No me3** · *2026-11-06 · Decided by the owner; predates §19*

**Question.** None was put: a standing ruling the owner gave on 2026-11-06, before the design's questions were drawn up, recorded in CLAUDE.md that day.

**Decision.** me3's policy forbids all LLM use in its project. EldenNet uses nothing from me3: no code, crates, APIs or mod-host features, and no presence in its spaces (code, issues, discussions, Discord). EldenNet is a loader-agnostic native DLL with its own launcher, and merely compatible with me3: a player may list it as a native in their own me3 profile.

**Recorded in.** CLAUDE.md, Owner decisions ("No me3"); applied by the design from the start (DESIGN, header).

*Note (2026-12-26).* EldenNet's launcher recognises it, by the owner's word (O271's later note: "Modengine2 or
Modengine3"): a profile file near a copy of the game, or Windows' own record of a program for such files. It reads
names of files, opens nothing of it, and shows the name on the copy's card. The ruling above stands as it is. Whether
the launcher may start the game through it is O273.

**See also.** O5 (own launcher; me3-native documented for ERSC users).

## O48

**No fromsoftware-rs** · *2026-11-06 · Decided by the owner; predates §19*

**Question.** None was put: a standing ruling the owner gave on 2026-11-06, before the design's questions were drawn up, recorded in CLAUDE.md that day.

**Decision.** fromsoftware-rs ships NON-AI licence files and comes from the same community. EldenNet has its own game-access layer instead. Write our own code; never copy code from fromsoftware-rs or me3. Any fact about game structures (names, layouts, patterns, IDs) is verified independently, in game or by startup self-tests, before EldenNet relies on it.

**Recorded in.** CLAUDE.md, Owner decisions ("No fromsoftware-rs"); applied by the design from the start (DESIGN, header; §4.7).

**See also.** O3 and O4, which settle the backend and the sources in the design's terms; O27.

## O49

**Our own event engine** · *2026-11-06 · Decided by the owner; predates §19*

**Question.** None was put: a standing ruling the owner gave on 2026-11-06, before the design's questions were drawn up, recorded in CLAUDE.md that day.

**Decision.** Elden Ring has no event bus. EldenNet detects events itself (snapshot diffs, an event-flag watcher, later hook-based sources behind the same interface).

**Recorded in.** CLAUDE.md, Owner decisions ("Own event engine"); the design's Augur (§6).

**See also.** O28 and O45 build on Augur; §7.8 keeps Augur and its event model whatever Min's blueprint brings (O53).

## O50

**The review's two rules: the title-screen clause and sheltered places** · *2026-11-06 · Accepted by the owner with O1–O24; outside §19's table*

**Question.** Put to the owner with O1–O24, as the two rules the adversarial review adopted (process/review.md §4.3, item 11): the title-screen gate clause (review §3, item 1) and the sheltered-context definition (review §3, item 15).

**Decision.** Both rules stand. *The title clause* (§3.4): at the title screen there is no `PlayerGameData`, so no role can be read; there the gate is clean only if the lobby is `None`, no anti-cheat module is loaded and the `session` group is healthy, and the clause permits network calls for the wizard and the silent self-test (§11.5) and nothing else: speech stays dormant until a world is loaded (ARCH §5.1). *Sheltered places* (§8.1): they waive the two hostile-distance checks of the safe context, never the boss and combat checks, and let the nearest-persona rule reach 8 m instead of 5 m: the Roundtable and resting at a grace (once S6 verifies its flag).

**Recorded in.** CLAUDE.md, Owner decisions ("Design defaults accepted"); process/review.md §4.3 ("both rules in item 11 stand"); DESIGN §18 (the title-screen gate and sheltered-context rows).

## O51

**Quest and world awareness** · *2026-11-06 · Decided by the owner (a requirement); outside §19's table*

**Question.** None was put: a requirement the owner set on 2026-11-06, recorded in CLAUDE.md that day.

**Decision.** Important NPCs know the state of their own quest and of related quests, and the stage the world is in (for example, that the star has fallen since Radahn's death).

**Recorded in.** CLAUDE.md, Owner decisions ("Quest and world awareness"); DESIGN §10.6 ("Owner requirement (2026-11-06)") and MEM §12 carry the design.

**Led to.** O28, O29 and O30 (news raised unprompted, C14 gating, which reactions); O36 (positive grounding) and O43 as updated (bios stay stage-independent; stages stay the personas' and GraceUI's Playthrough page's) build on it.

## O52

**Studying SkyrimNet's dashboard in a sandbox** · *2026-11-07 · Decided at the owner's request; superseded by O53 the same day*

**Question.** None was put: an exception the owner asked for, for GraceUI's research, recorded in CLAUDE.md on 2026-11-07, when SkyrimNet could still be used for ideas, architecture and published numbers only.

**Decision.** One exception, at the owner's request: SkyrimNet's dashboard's pre-built web bundle may be run to study the UI's structure, served on loopback in a headless browser with every outside request blocked. Only what the browser shows is looked at; the bundle's source is never read, searched or copied.

**Recorded in.** CLAUDE.md, Licences (until O53 replaced it); GraceUI's research note on SkyrimNet's dashboard (SND) was made under it.

**Later changes.** *2026-11-07, by O53:* superseded; SkyrimNet's engine and content, its dashboard included, may now be used, copied and adapted.

## O53

**SkyrimNet: building on Min's engine blueprint** · *2026-11-07 · Decided by the owner; outside §19's table*

**Question.** None was put: the owner's decision of 2026-11-07, recorded in CLAUDE.md that day, after SkyrimNet's author, Min, offered the engine blueprint.

**Decision.** SkyrimNet's author, Min, gives EldenNet the engine blueprint (SkyrimNet's game-agnostic core) to work with, knowing EldenNet is built with AI assistance, and EldenNet's foundation will be based on SkyrimNet. So we may use, copy and adapt SkyrimNet's engine and content (code, prompts, templates, bios, configuration, the dashboard) for Elden Ring. Credit SkyrimNet and Min as Min wishes, keep every licence and notice file that comes with what we take, and never present EldenNet as SkyrimNet itself or claim more endorsement than Min has given. Once the owner supplies the blueprint it is our foundation: we read, build, run and modify it. The older copies under `_untrusted` stay read-only reference. What EldenNet adopts from Min's engine is the owner's call once its blueprint arrives; nothing of the engine core is adopted until its licence and the owner's terms are recorded (§7.8).

**Recorded in.** CLAUDE.md, Licences ("SkyrimNet (owner's decision, 2026-11-07)") and Owner decisions ("The full roster"); DESIGN header (licence hygiene) and §7.8 ("Deferred until Min's blueprint"). GraceUI's CLAUDE.md applies it to GraceUI (GraceUI G12).

**Supersedes.** The earlier rule that SkyrimNet gives ideas, architecture and published numbers only (SN00 §7, and CLAUDE.md until this decision on 2026-11-07), and O52's sandbox-only exception.

**Waiting.** The blueprint itself; then the owner's decision on what EldenNet adopts, which O45's roster and O46's bio wait for.

*Later (2026-11-15):* the owner supplied Min's engine: FatelessAiEngine 0.2.0, a closed Windows DLL under a binary
licence, with MIT headers (WHY§95). EldenNet may ship it unmodified inside its releases and builds on its interface;
it may not change it, so "read, build, run and modify" does not reach the engine itself. What Min gives in a form we
may adapt (prompts, templates, configuration, the dashboard) follows this decision as written, each under its own
licence. What EldenNet adopts is put as O80 to O83 ([proposal 0003](proposals/0003-adopting-the-engine.md)).

*Later (2026-11-15):* the owner chose our own engine instead (O84): EldenNet takes SkyrimNet's proven logic and
structure, not its prompts, and does not use Min's DLL. What Min gives in a form we may adapt stays open to us under
this decision, each under its own licence.

## O54

**An early, numbers-only roster census** · *Put 2026-11-07 · Decided by the owner 2026-11-08*

**Question.** May `en-tools roster-scan` (with the parts of `identity-fill` and `fmg-import` it needs) be built, and the numbers-only census run on the author's machine (names kept there, the index getting ids and numbers only), before Min's blueprint arrives and before O46 is decided? **Options:** (a) wait for both prerequisites, as DESIGN §7.8 plans; (b) build those tools and run the numbers-only census now, since it depends on neither.

**Recommendation.** (b): it settles the roster's numbers and leads early, against K29's schedule risk, and commits nothing of the bio's structure.

**Decision.** Neither as put. Nothing of EldenNet is built before Min's blueprint arrives, `roster-scan` and the tools beside it included; the game's own data (its ids and such) is researched and documented now, as standalone research for EldenNet, usable whatever the blueprint brings. Where that data comes from (an online database, a modding tool's exports, or a Python tool of our own reading the owner's install) is researched first (ER08) and then put to the owner as O55. The owner's words: "Can we carry out this research as a standalone documentation for EldenNet? What I mean is that there is no point to build yet until we get the Blueprint engine, but we could gather data about the game itself to get data about IDs and such. That is usable information regardless. Is there a database online that we could access for what we need? what source should we use? should we extract from game files with a tool like DSmapstudio (perhaps we could write a python tool to work with it that could easily extract info for us)?"

**Follows from.** DESIGN §7.8 (Schedule risk) and K29.

## O55

**Smithbox as the source our game-data tools read** · *2026-11-08 · Decided by the owner*

**Question.** None was put as such: while O54's research was asking where the game's data should come from (an online database, a modding tool such as DSMapStudio, or a Python tool of our own; the owner had asked "should we extract from game files with a tool like DSmapstudio (perhaps we could write a python tool to work with it that could easily extract info for us)?"), the owner chose.

**Decision.** Smithbox (the maintained successor of DSMapStudio) is the source our tools read: the owner exports from their own install with it, and our own tools (`fmg-import`, `identity-fill`, `roster-scan`, ARCH §12.3, and any research tool written before them) read those exports on the owner's PC, names kept there and only numbers and ids leaving it. Other sources serve only as leads to cross-check. Adopting it waits for its licence and any AI clause or policy to be read (CLAUDE.md: check a dependency's licence before adopting it), in ER08. The owner's words: "also about Smithbox, let's use that for our tools."

**Follows from.** O54; O48 (facts verified independently before EldenNet relies on them); ARCH §12.3.

**Later changes.** 2026-11-08, the same day: ER08 §3.1 read Smithbox's licence and stance. It is plain MIT with no AI clause, and openly built with an AI coding agent, so nothing stops adopting it; it is adopted under five conditions (ER08's TL;DR): EldenNet never bundles, mirrors or redistributes Smithbox, whose repository carries the game's own regulation files, and our tools read only exports from the owner's own install; our tools take numbers only from that data, never Smithbox's names, annotations or layouts as facts (O48); none of its me3 features is used (O47); its loopback server, which can write into the running game, is switched off in its `Startup.json` unless a read-only client of ours uses it; and the GPL duties of the SoulsFormats it ships fall on whoever redistributes it, not on reading its exports. How far our tools go before the blueprint is O56.

## O56

**How far our game-data tools go before the blueprint** · *Put and decided by the owner 2026-11-08*

**Question.** With Smithbox as the source (O55), how far should our tools go before Min's blueprint arrives? (O54 builds nothing of EldenNet before then; O55 allows "any research tool written before them".) **Options** (ER08 §6): (a) **document only**: ER08 and a census procedure in our own words, no script until `roster-scan` is built after the blueprint; (b) **a small research script** on Smithbox's param and text exports (about 3–5 days of work): standalone, outside `en-tools`, Python's standard library only, run by the owner on their PC; it writes the census with names into the git-ignored `roster.local/` and a numbers-only lead file (NpcParam rows per form, `nameId`s, talk ids as metadata) with its provenance; entity ids, model ids, boss bars and flag blocks wait for the in-game captures S1, S2 and S6, with public leads meanwhile; `roster-scan` replaces it later; (c) as (b), plus a read-only client of Smithbox's loopback server for map placements (entity ids, models): 2–4 more days, two more libraries, and a server that can also write into the running game; (d) as (c), plus readers of our own for talk and event scripts, or reading the install directly (about 20–30 days, and the game's compression library and keys on EldenNet).

**Recommendation.** (b), with ER08 §7's recommendations as its defaults: no tool of ours decodes the game's compression or decrypts its files; only the ids a feature binds are committed, in a numbers-only research file under `docs/research/` after the privacy sweep and a numbers-only check, until `identity/characters.toml` takes them; the expansion's numbers are gathered in the same pass, marked as such; neither fstools-rs nor SoulsRandomizers is used, even as leads; slugs come from the name a first meeting shows. *Why:* it gives the game's ids now, usable whatever the blueprint brings, for a week's work at most, with no keys and no binary parsing, and keeps Smithbox at arm's length (its files in, numbers out). What (c) and (d) add are numbers the design captures and verifies in game anyway. *What it gives up:* entity, model and boss-bar leads before the captures.

**Follows from.** O54, O55, O48; ER08 §6 and §7; DESIGN §7.8.

**Discussion.** 2026-11-08: asked to choose, the owner asked first to be shown the options: "let's talk about this first, what is the cleanest and problem free method to extract game data, what game data do we need right now, do we know well enough Smithbox, what kind of extracted data do we need (that's relevant to your questions that you offer, I don't know well enough to answer, so educate me first, explain various options and their benefits." The explanation was given in the conversation; the question stays Open.

**Discussion.** 2026-11-08, after the explanation: the owner chose a dry run first. "good idea, let's do that first so we can test what we can extract from Smithbox." `tools/gamedata/smithbox_inspect.py` reads the owner's own Smithbox exports (NpcParam, TalkParam, the item text containers) on their PC and prints counts and checks only, never a name or other game text; the owner pastes its report into the conversation, and O56 is decided from it.

**Decision.** Beyond the options as put: a tool of its own, **DataPiler**, in a public repository of its own. Started from an executable, it opens in the browser as a tab with all its tools: Smithbox's status, extraction by data type or bundle, a drop zone for job files the assistant writes (it runs the job and writes a file the owner shares back), a PowerShell terminal window and logging. Its buttons fetch data through Smithbox's local server with read calls only, while the game is closed (the server-link part of option (c)), with guided exports for what the server does not serve, such as the game's text; its design is asked of the PandorumLLM session. DataPiler's own decisions DP1 to DP5, in its `docs/DECISIONS.md`, record the details and the owner's words. The owner's words here: "can you make this Smithbox plugin to come with established repo, executable to run, http UI, and interactive button that run tools. [...] for the design you could ask PandorumLLM agent (write request)." The dry run stays available meanwhile.

## O57

**Three kinds of game data, and live tracing for every feature** · *2026-11-08 · Decided by the owner*

**Question.** None was put: the owner's direction of 2026-11-08, given while O56 was discussed.

**Decision.** EldenNet keeps three kinds of game data apart: (1) **research extraction**: offline, on the owner's PC, from the owner's own install (Smithbox's exports, O55 and O56), giving documentation and leads, never shipped; (2) **the framework's data**: the data files EldenNet builds and ships for its functions (the identity bindings and the roster index, the flag catalogue, regions, NPC types), made from those leads and verified (O48) before EldenNet relies on them; (3) **live tracing during play**: what EldenNet's game-access layer and event engine read and detect while the game runs (the characters near the player, flags, boss bars, places, combat and status), on which every feature depends. How the data is got does not matter, so long as everything needed is got; what must hold is that EldenNet can trace and monitor events, NPCs and data during play so that every feature works. A coverage map checks it: each feature, the live data it needs, how EldenNet reads it in game, how that is verified, and the gaps.

**Owner's words.** "Also, we need to make clear distinction between data extraction for research and general data collection for the AI framework functions, and in-game live event and data tracing/monitoring for the AI framework in action (during gameplay). I don't mind how we get the data as long as we get what we need, we just need to ensure that EldenNet will be able to track/trace/monitor events, NPCs, data during gameplay so that all features work."

**Follows from.** O45, O48, O49, O51, O54, O55, O56.

## O58

**Preparing the live checks before the blueprint** · *2026-11-15 · Decided by the owner, as recommended (open since 2026-11-08)*

**Question.** Live tracing is verified only in game (DATA §1.4), and every capture waits for the first build, which follows Min's blueprint (DATA §3.2). Should anything be prepared now, without building EldenNet? **Options** (DATA §4): (a) **wait**: prepare nothing until the blueprint, so the capture plans and saves are made when v0.1's spikes start; (b) **prepare now, without building**: write the capture plans in our own words (S6's expectation scripts, the S1 and S2 capture routes and the checkpoint list, the roster batch by batch), and the owner keeps a save before each named boss fight and each later form of a roster NPC as they play (about 40–60 for S2 alone), copies on their own PC, never committed, kept apart from any save they take online; (c) as (b), plus a standalone read-only spike build (the game-access layer, the recorder and the debug view, no model and no network) before the blueprint, so the in-game spikes can run early.

**Recommendation.** (b). It builds nothing, so O54 holds; it serves whatever the blueprint brings, since the game-access layer, Augur and identity by verified keys are unchanged by it (DESIGN §7.8); and it takes the slowest part of the captures, preparing the saves, off the critical path (K29). *What it gives up:* some of the owner's play time, and plans that may need revising once the blueprint is known. (c) would find a failing live source sooner, but with code written before its foundation is known; it stays a later choice if the blueprint is long delayed.

**Decision.** (b): prepare now, without building. The capture plans are written in our own words (S6's expectation scripts, the S1 and S2 capture routes and the checkpoint list, the roster batch by batch), and the owner keeps a save before each named boss fight and each later form of a roster NPC as they play, on their own PC, never committed, kept apart from any save taken online. Nothing of EldenNet is built, so O54 holds.

**Owner's words.** "okay go with O58 option b, prepare now".

**Follows from.** O54, O57; DATA §3 and §4; DESIGN §7.8, §16.1.

*Later (2026-11-16):* the saves are dropped. The owner asked what they were for ("A save for what? isn't EldenNet
constantly saving its latest state? There is only 1 save in Elden Ring per character which is constant auto save."):
copies of the game's one save file, kept before each named boss fight and each later form of a roster NPC, so that
the in-game checks could start at those moments without replaying. Offered keeping them with a helper, putting them on
hold, or dropping them, the owner chose "Drop it": no prepared saves; the in-game checks run during a normal
playthrough once EldenNet runs in game, and a check that fails waits for the next chance. The capture plans written
under (b) stay. Roadmap S6.3.t is dropped.

## O59

**Where the game's id leads go** · *2026-11-08 · Decided by the owner, as recommended*

**Question.** ER08 §7 item 3 left open how much of an id index may be committed, and where. With DataPiler sharing ids only for rows a job picks for a purpose (DataPiler's DP8), where do the leads the owner shares go? **Options:** (a) **a research file**: a numbers-only file under `docs/research/`, each lead marked unverified, with DataPiler's provenance block, replaced by EldenNet's own identity data (`identity/characters.toml`) once EldenNet runs and checks them in game; (b) **not committed yet**: the leads stay in the conversation and the owner's share folder until EldenNet is built.

**Decision.** (a). Only the ids a feature binds (each named character's row ids per form and name number, and later entity ids, boss-bar name ids and flag block bases) are committed, in a numbers-only research file under `docs/research/`, each with `verified = false` and the share file's provenance, after the privacy sweep and a numbers-only check; EldenNet's own identity data replaces it once the leads are checked in game (O48).

**Owner's words.** "A research file (Recommended)".

**Follows from.** O54–O57; ER08 §5 and §7 item 3; DataPiler's DP8.

## O60

**The implementation language: C++ expected, settled at the blueprint** · *2026-11-08 · Decided by the owner (direction); confirmed the same day*

**Question.** GitHub labels EldenNet a Python project, since its only code so far is its Python tools. The design says one Rust `cdylib` (DESIGN §2.1), chosen on 2026-11-06 because research found Rust's `fromsoftware-rs` the only maintained typed SDK for the game and hudhook a proven Rust overlay (ER02, ER00); O47 and O48 then excluded fromsoftware-rs and me3, and O53 made SkyrimNet, a C++ SKSE plugin, EldenNet's foundation. Should EldenNet and GraceUI be written in C++? **Options:** decide now, or when Min's blueprint arrives, as part of adopting it (roadmap S8). **Recommendation:** decide at the blueprint; C++ if the blueprint is C++, which is likely.

**Decision.** Wait for the blueprint, with C++ as the expected route for both EldenNet and GraceUI's in-game parts. Python stays for the tools (the sweep, `wp`, the page builders, DataPiler), and GraceUI's browser view stays a web app (G3). When the blueprint is adopted, the design is re-based on C++: the game-access layer, the event engine and the rest of the core, and the overlay, where O25's hudhook (Rust) gives way to a C++ overlay, a change to O25 and to GraceUI's G15 that the owner approves then.

**Owner's words.** "We should wait for the blueprint, but it sounds like C++ would be the right route either way, for both EldenNet and GraceUI."

**Follows from.** O25, O47, O48, O53; GraceUI G3, G15; DESIGN §2.1; ER00, ER02.

**Later changes.** 2026-11-08, the same day: asked on SkyrimNet's Discord whether the blueprint engine is in C++, Min answered: "Yep! It's C++". So the language is settled: EldenNet and GraceUI's in-game parts are written in C++, and the design is re-based on C++ when the blueprint is adopted (roadmap S8.1.e). The overlay that replaces hudhook still needs the owner's approval when it is chosen, as a change to O25 and G15.

## O61

**Which kinds of creature and enemy may speak** · *2026-11-09 · Decided by the owner, as recommended*

**Question.** DESIGN §7.1 gives generic humanoids an archetype card (barks and a one-line call-out reply) and keeps the
voiceless kinds mute. Which of the kinds that never speak in game, and are not plainly human, may speak by the game's
lore? **Options:** (a) **the evidence rule**: a kind may speak only if the game itself shows one of its people speaking,
and every other kind stays mute; (b) humans and human-like peoples only; (c) anything with a mind, trolls, Misbegotten,
giants and dragons included.

**Decision.** (a). The kinds it lets speak, each a lead to check before its archetype card is written (O48): demi-humans
(a demi-human speaks in game), living jars (a warrior jar speaks), the beastmen of Farum Azula (a beast clergyman
speaks), man-serpents (transformed people, and their lord speaks as a serpent), albinaurics, Omens and the expansion's
Hornsent. Each speaks in a manner its archetype card sets (crude, few words, archaic and so on), never in another
people's voice. With no speaker shown in game, Misbegotten, trolls, giants, dragons and the Kindred of Rot stay mute, as
do constructs, the undead, spirits and beasts. A humanoid silent by its own nature or vow stays silent. A new speaker
found in the game's own content can move a kind across, by a dated note here.

**Dragons and languages.** Asked whether dragons speak a tongue of their own, as in Skyrim: the game shows no dragon
language and no dragon speaking (its dragon powers come by Dragon Communion, not by words), and no other spoken language
than the one common tongue its peoples share, so dragons stay mute and EldenNet invents no language. DESIGN §1.2's
later-version seam, "creature voices told in words", is where a dragon's roar could be described.

**Owner's words.** "I like your logic, so I would go with choice "a"".

**Follows from.** DESIGN §7.1 (tiers E and F), §7.5; O48; the positive grounding of spoilers (2026-11-07).

**Later changes.** *2026-11-09:* named bosses follow their kind. A dragon (Placidusax and the other dragons), a giant
(the Fire Giant) or a beast (the Elden Beast) stays mute even with a bio, as its kind shows no speaker in game; the bio
still serves the roster and what others know of it. A silent boss of a speaking people (Radahn, for one) may speak
combat lines through its bio, in a voice generated for it (O62).

## O62

**Voices from the game's own voice recordings** · *2026-11-09 · Decided by the owner*

**Question.** DESIGN §1.2 listed cloning the cast's voices under Never, following ER03's advice (generic TTS voices per
archetype, for the legal and ethical risk of cloning the original voice actors). Asked which NPCs have voice samples,
what can serve which, and which wanted speakers have none, the options put were: (a) keep Never, with generic and
designed voices; (b) voices cloned on the player's PC from their own install, as Skyrim mods do; (c) licensed voices.
The recommendation was (a).

**Decision.** (b), as SkyrimNet does it: EldenNet's TTS (v1.5, O8) generates speech from the game's own voice
recordings, each character in its own voice where the game voices it (SkyrimNet keys its voices by Skyrim's voice types
and clones them from the game's own `.fuz` files, SN00 row 34). What follows from the rules that stand:

- The samples come from the player's own install, on the player's PC (the voice banks in `Game/sd`, ER03), and stay
  there, as game text does. EldenNet never commits, ships or uploads game audio, samples or voice models.
- `voice_key` resolves the character's own game voice first (NPC §10.8). Which game voice serves a speaker the game
  never voices (generic humanoids, O61's kinds, silent bosses) is settled in v1.5's design, by archetype, body type and
  age band.
- What Min's engine blueprint brings for TTS is adopted then (O53).
- The mod page states that the voices are AI-generated from the player's own game files, as Nexus Mods' AI disclosure
  asks. *Later (2026-12-26):* the page on GitHub states it; there is no other for now (O22's later note).

This supersedes DESIGN §1.2's Never entry and ER03's voice-design note.

**Owner's words.** "we will absolutely use the game provided voice samples and generate based on those with TTS, just like SkyrimNet does"

**Follows from.** O8, O53, O61; DESIGN §1.2; ER03; SN00 row 34.

**Later changes.** *2026-11-09, the owner:* "As for those without voices, we might going to need to generate voices that
are appropriate." A speaker the game never voices (generic humanoids, O61's speaking kinds, a silent boss of a speaking
people) gets a voice generated to fit it, designed from a description (its archetype, body type and age band, or its
bio), rather than another character's voice. Being made from no one's recordings, such voices may ship as EldenNet's
own if the licence of the tool that makes them allows it, checked in v1.5. *2026-11-09, the owner, on SkyrimNet's Beta30 (rc2), whose
creature voices give skeletons and flame atronachs voices of their own, shared voices that need no voice consent:*
"Maybe we could use some of those voices too." They may serve where they fit, under O53's permission, once Min
confirms they are SkyrimNet's own to give and says how they were made; any shipped with EldenNet keep their notice and
credit.

*2026-12-11, by O217:* a silent boss is taken out of the note above: a boss with no voice sample in the game gets no
generated voice and speaks no line, though one that is otherwise a conscious being may have written lines as memory and
story. Speakers that are not bosses keep the note as it stands.

## O63

**Melina: mute, or a voice of her own** · *2026-11-09 · Decided by the owner, as recommended*

**Question.** O19 keeps Melina silent and never bound, for reasons the design gives in NPC §1.3 and ER04 §10 item 8: she
is reached through the grace menu and cutscenes, not as a world NPC EldenNet can walk up to and chat with, and a
read-only v1 cannot add an option to the grace menu; she also carries some of the game's heaviest spoilers. The owner
sees no reason for her silence. In the lore she travels with the Tarnished unseen, and the game voices her fully.
**Options:** (a) keep her mute in v1, as now; (b) a character profile like every named NPC's, with a conversation in
EldenNet's own overlay while the Tarnished rests at a site of grace, once she has met them, her knowledge gated by the
stages already reached (positive grounding); (c) a full persona with a stage track, a seventh beside the six, in a later
version. **Recommendation:** (b) for v1.0, with (c) as a later step.

**Decision.** (b). Melina gets our own character profile in v1.0, like every named NPC (O43), in her own game voice
when TTS comes (O62). She converses only in EldenNet's own overlay while the Tarnished rests at a site of grace, once
she has met them, never elsewhere; her knowledge is gated by the stages reached (positive grounding). Her own profile is
the only binding (a player's may not replace it). A full persona with a stage track (c) stays a later step.

**Owner's words.** "for Melina, I would go with "b"".

**Later changes.** *2026-12-23, O242:* she no longer needs the Tarnished to rest. From her accord on she counts as
standing at every site of grace, and she may speak first.

**Follows from.** O19, O43, O45, O62; NPC §1.3; ER04 §10 item 8.

## O64

**Where the privacy sweep lives, and EldenNet's history** · *2026-11-15 · Decided by the owner, as recommended*

**Question.** The privacy and safety sweep (`tools/privsweep`) had been committed to EldenNet, a public repository,
since 2026-11-06, as a copy of the one in the owner's private Skyrizz repository. A public copy publishes the sweep's
rules and `personal.txt`, the owner's personal words as single SHA-256 hashes beside their salt, which a list of names
can test quickly. **Options.** Where it lives: (a) only in the private Skyrizz repository, installed from that checkout
in every session; (b) a new private repository of its own; (c) unchanged. EldenNet's history: (a) rewritten without
it, force-pushed, and the old commits purged by GitHub Support; (b) the repository made private; (c) left as it is.
**Recommendation.** (a) and (a).

**Decision.** (a) and (a). The sweep lives only in the private Skyrizz repository: EldenNet's copy is removed, its one
allow line of its own (the toolchain's licence notices that ship with DataPiler) moved to Skyrizz's list, and the
session-start hook installs the sweep from the Skyrizz checkout beside this one, so a session on EldenNet, GraceUI
or DataPiler needs Skyrizz attached. EldenNet's history was rewritten without `tools/privsweep` on every branch and
force-pushed the same day; the old commits stay reachable through the closed pull requests until GitHub Support
purges them, which the owner asks for.

**Owner's words.** "the sweep tool is only supposed to be your cloud drive no? shouldn't upload to public repo"; then
"Only in private Skyrizz" and "Rewrite and purge".

**Follows from.** The privacy rules of CLAUDE.md; Skyrizz's d414.

## O65

**How EldenNet itself may hook** · *2026-11-15 · Decided by the owner, as recommended (open since 2026-11-15)*

**Question.** Since GraceUI's G15 the design says EldenNet hooks nothing and links no hook library (DESIGN R12,
GraceUI's invariant 16), which leaves no way to add the hooks EldenNet's design keeps open for later: the hook-based
event sources of O49 (ARCH §8.11) and the save redirect of DESIGN §3.6. The evidence rules out two hook libraries on
one function, not one library per process (WHY§86). **Options:** (a) **its own hook library, for functions GraceUI does
not hook**: game functions, and system functions GraceUI leaves alone, each installed once after GraceUI's, chained and
never removed, each needing its spike and the owner's approval before it ships; (b) **a hook service in GraceUI's
interface**, so one library stays in the process; (c) **decide per feature**, when the first hook is proposed.

**Recommendation.** (a). It matches what the evidence rules out, keeps GraceUI read-only towards the game, and keeps
EldenNet's features in EldenNet's releases. *What (a) gives up:* a second hook library in the process, which is safe
only while the two never share a function, so EldenNet's CI checks its targets against GraceUI's published list.

**What each answer changes.** (a): GraceUI's invariant 16 becomes "GraceUI's functions have one owner" (no consumer
hooks a function GraceUI hooks; EldenNet's own hooks on other functions follow its R12), and R12 is rewritten to match.
(b): GraceUI's interface gains a hook service and its read-only rule an exception. (c): R12 stays "EldenNet hooks
nothing".

**Owner's words so far.** "I lay towards (a), but I want to discuss this further" (2026-11-15).

**Decision.** (a). EldenNet may link one hook library of its own and hook game functions, and system functions GraceUI
does not hook, never a function on GraceUI's published list; each hook is installed once, after GraceUI's `connect`
has answered, chained and never removed, and each needs its spike and the owner's approval before it ships; the
library is chosen with the first hook, its licence checked first. GraceUI's invariant 16 becomes "GraceUI's functions
have one owner", and R12 is rewritten to match.

**Owner's words.** "all five as recommended" (2026-11-15, answering O65 to O69 together).

**Follows from.** GraceUI's G15 and the design fold (WHY§84); [proposal 0001](proposals/0001-plugins.md) §2, §3, §12.

## O66

**Content plugins** · *2026-11-15 · Decided by the owner, as recommended (open since 2026-11-15)*

**Question.** Should players be able to install packs of character profiles, NPC cards, lore and layers on shipped
profiles that other people made, checked and loaded by EldenNet like its own content, with a manifest and a place
between EldenNet's shipped content and the player's own overrides? **Options:** (a) **yes, in 1.1**, as proposal 0001
§5 describes; (b) **in v1.0**; (c) **not planned**: the player's own overrides stay the only way to change content.

**Recommendation.** (a). Content plugins are mostly the layering EldenNet already has (ARCH §11.6), plus a manifest and
an installer, and they cannot run code: game facts, the spoiler machinery, prompts and event rules stay EldenNet's. In
1.1 they do not delay v1.0. *What (a) gives up:* players wait one release.

**What each answer changes.** (a) and (b): proposal 0001 §5 joins the design (ARCH §11.6's layers, DESIGN §11.4, the
Content packs page, GraceUI's D46 amended) and its §10's rows apply; (b) moves it into v1.0's scope. (c): §5 and §6 fall
away.

**Decision.** (a): content plugins in 1.1, as proposal 0001 §5 describes: character profiles, NPC cards, lore and
layers on shipped profiles, checked as EldenNet's own content and loaded between the shipped content and the player's
overrides. Game facts, the spoiler machinery, prompts and event rules stay EldenNet's.

**Owner's words.** "all five as recommended" (2026-11-15, answering O65 to O69 together).

**Follows from.** The owner's request for easy plugin installation (2026-11-15); [proposal
0001](proposals/0001-plugins.md) §4, §5, §12.

## O67

**How plugins are installed** · *2026-11-15 · Decided by the owner, as recommended (open since 2026-11-15)*

**Question.** **Options:** (a) **both routes**: the Plugins folder (a folder or a `.zip`), checked and installed by
EldenNet's launcher before the game starts and working with mod managers; and the dashboard's drop zone with an Add
file button, in the browser only, this PC only (never a paired device) and never for code, applied at once for content
that reloads live and otherwise at the next start, uninstalling the same way; (b) **the folder only**; (c) **the
dashboard only**.

**Recommendation.** (a). The folder works with mod managers and without the game running; the dashboard is the quick
way while playing; one installer and one set of checks serve both (proposal 0001 §6). *What (a) gives up:* GraceUI
gains an upload route, since its frames are capped at 16 KiB, and its server suite must cover it.

**What each answer changes.** (a): proposal 0001 §6 as written; GraceUI is asked for the upload route (a G-question
there). (b): §6.2 falls away, and GraceUI needs nothing. (c): §6.1 falls away, and code plugins need another route, or
none.

**Owner's words so far.** "Or perhaps both routes? what do you think?" (2026-11-15).

**Decision.** (a): both routes into one installer. The Plugins folder (a folder or a `.zip`), installed by the launcher
before the game starts; and the dashboard's drop zone and Add file, in the browser only, this PC only, never for code.
Content applies at once where it reloads live, the rest at the next start; uninstalling works the same way. GraceUI is
asked for the upload route (GraceUI G28). *Later (2026-11-15):* GraceUI's G28 decided (a) the same day: one narrow route
on the loopback listener, for a space's sensitive file commands, with a one-use ticket (GraceUI §7.2 item 18).

**Owner's words.** "all five as recommended" (2026-11-15, answering O65 to O69 together).

**Follows from.** The owner's request (2026-11-15); [proposal 0001](proposals/0001-plugins.md) §6, §12.

## O68

**Code plugins** · *2026-11-15 · Decided by the owner, as recommended (open since 2026-11-15)*

**Question.** Should other modders' DLLs be able to use EldenNet's characters, memories, lore, events and model calls
through a published interface, as SkyrimNet's plugins use SkyrimNet's (WHY§87)? **Options:** (a) **designed now, built
and opened after v1.0**: `EldenNet_RequestApi` with GraceUI's ABI rules, projections only and never keys, model calls
within EldenNet's pacing, budget and gates; EldenNet loading enabled code plugins from its Plugins folder once it has
reached Ready after its gate, each turned on once by the player in the launcher with its hash shown; a player's own
loader also able to start one; (b) **never**: content plugins only; (c) **with v1.0**.

**Recommendation.** (a). It is what makes EldenNet a framework other mods can build on, as SkyrimNet is, while v1.0
stays minimal; the interface is re-checked against Min's blueprint when it arrives (O53, O60). *What (a) gives up:* a
public interface to support for years, and the trust that comes with loading other people's code.

**What each answer changes.** (a): DESIGN §13 gains the seam, and proposal 0001 §7 is designed in ARCH after v1.0.
(b): §7 and §8 fall away. (c): §7 moves into v1.0's scope.

**Decision.** (a): code plugins through a published interface (`EldenNet_RequestApi`, with GraceUI's ABI rules),
designed now as a seam, built and opened after v1.0 with a preview first. Projections only, never keys; model calls
within EldenNet's pacing, budget and gates; EldenNet loads enabled code plugins from its Plugins folder once it has
reached Ready, each turned on once by the player with its hash shown, and a player's own loader may start one. The
interface is re-checked against Min's blueprint when it arrives.

**Owner's words.** "all five as recommended" (2026-11-15, answering O65 to O69 together).

**Follows from.** The owner's question of 2026-11-15; [proposal 0001](proposals/0001-plugins.md) §7, §12.

**Later changes.** 2026-11-15: O70 moves code plugins out of the game: they run in the plugin cluster by default, or
detached in a host of their own; only plugins that must draw in game or patch the game run inside it.

## O69

**Hooks for code plugins** · *2026-11-15 · Decided by the owner, as recommended (open since 2026-11-15)*

**Question.** If a code plugin needs to patch the game, should EldenNet patch it for the plugin, so that two mods never
patch one function? **Options:** (a) **not at first**: a plugin patches on its own, and the guide tells it never to hook
a function GraceUI or EldenNet hooks, from lists both publish; (b) **a hook service of EldenNet's**, with O65 (a)'s
library, one owner per function, a second request for a hooked function refused with the owner's name; (c) **never**.

**Recommendation.** (a). The interface covers what plugins need first, and a hook service is better designed once real
plugins ask for it. *What (a) gives up:* until then, two plugins could patch one function and break each other.

**What each answer changes.** (a): the guide's rule and EldenNet's published list. (b): EldenNet's interface gains hook
calls, after code plugins have shipped. (c): the guide forbids patching for EldenNet plugins.

**Decision.** (a): not at first. A code plugin that patches the game does so on its own, never on a function GraceUI
or EldenNet hooks, from the lists both publish; a hook service may follow once code plugins have shipped and one is
needed.

**Owner's words.** "all five as recommended" (2026-11-15, answering O65 to O69 together).

**Follows from.** O65, O68; [proposal 0001](proposals/0001-plugins.md) §8, §12.

## O70

**Where code plugins run, and what happens when they stop** · *2026-11-15 · Decided by the owner, as the owner designed
it*

**Question.** Inside the game process (O68), a code plugin cannot be stopped without stopping the game: a crash in a
plugin's own code ends the game. The owner asked for validators and safeguards by kind, and then designed the answer
([proposal 0001](proposals/0001-plugins.md) §13).

**Decision.** One plugin cluster outside the game: one plugin host process, started by EldenNet once it has reached
Ready, runs every code plugin whose row says Cluster. EldenNet keeps a separate link per plugin, so it knows which one
made each call and which one failed, and if the cluster crashes, the game and EldenNet stay alive. On the Plugins page,
a row per plugin with an On/Off switch and, for a code plugin, Cluster or Detached (a host of its own). When plugins
stop, a pop-up names the plugin, its title in another colour, with whatever else needs reporting, the X at the top
right, and four choices: Restart plugins; Restart plugins without the plugin; Restart plugins with the plugin detached;
Ignore (no plugins). The validator checks every plugin before it installs, and catches library clashes against every
installed plugin, on or off. Plugins that must draw in game or patch the game stay a separate, trusted tier inside it.

**Owner's words.** "would it be possible to design and add another layer for plugins, and run them as one cluster in
one process. EldenNet would still have link for each plugin and recognise them as separate plugins, and if one acts up
or crashes, EldenNet would know exactly which one done it. Then in this case the whole cluster would likely crash but
Elden Ring game and EldenNet would stay alive"; then "make this a pop up UI, stating plugin layer crashes due to plugin
<title>. and whatever else needs reporting there, then offer a choice to user to close down the pop up window (an usual
X button at the top right corner), text buttons: "Restart plugins", "Restart plugins without <crashed plugin title in
different text color>", "Restart plugins with <crashed plugin title in different text color> detached", "Ignore (no
plugins)""; "a list of plugins in rows, each row would have toggle switch: on/off, cluster (part of cluster), detached
(its own process)"; and "if a plugin such as that is already installed (even if the plugin is currently switched off)
the validator would catch incompatibilities" (2026-11-15).

**Amends.** O68's loading: code plugins run outside the game by default.

**Follows from.** O68; [proposal 0001](proposals/0001-plugins.md) §13.

## O71

**The launcher as the crash watcher** · *2026-11-15 · Decided by the owner, as recommended (open since 2026-11-15)*

**Question.** When the game itself crashes, everything inside it stops, the dashboard's server included, so only
something outside the game can record what happened. **Options:** (a) **the launcher stays in the background while the
game runs** and records any crash of the game (the module, the kind of error, the last log lines and events, the
plugins and mods loaded), and the next start explains it; players who use their own loader get the watcher started by
EldenNet; (b) **the launcher stays short-lived**, and fault finding after a crash has only EldenNet's own log; (c) **a
watcher program of its own**, separate from the launcher.

**Recommendation.** (a). Nothing inside the game survives its crash, and the launcher already holds the game's handle.
A full crash dump, if written, stays on the PC, since it can hold the player's keys and chats; the report a player
shares is a scrubbed summary. *What (a) gives up:* one small process for the length of a session, and the design's
"short-lived" launcher.

**What each answer changes.** (a): DESIGN §18's process model and ARCH §1.1 and §4; the watcher's checks join S0-D.
(b): proposal 0001 §13.7 falls away, and the plugins-stopped pop-up covers only plugin hosts. (c): as (a), with one more
program to ship and sign.

**Follows from.** O70; [proposal 0001](proposals/0001-plugins.md) §13.7.

**Decision.** (a): the launcher stays in the background while the game runs and records any crash of the game (where it
happened, the kind of error, the last log lines and events, the plugins and mods loaded), and the next start explains
it; players who start the game through their own loader get the watcher started by EldenNet. A full crash dump stays on
the PC; only a scrubbed summary is ever shared.

**Owner's words.** "Launcher stays as watcher (Recommended)".

## O72

**A sandbox for plugin hosts** · *2026-11-15 · Decided by the owner, as recommended (open since 2026-11-15)*

**Question.** Each plugin host could run with reduced rights, the kind of sandbox web browsers use, so that even a
hostile plugin could not read the player's files, reach the network or touch the game's memory unless its manifest asks
and the player allows it. **Options:** (a) **later, as an option**: after code plugins ship, a spike checks it on
Windows and under Proton; (b) **never**; (c) **from the start of code plugins**.

**Recommendation.** (a). It is the strongest protection, but it limits what honest plugins can do and may not work on
the Steam Deck, so it is better added once real plugins exist. *What (a) gives up:* until then, a hostile plugin can do
what any program the player runs can.

**What each answer changes.** (a): a spike after code plugins ship, and a field in the manifest. (b): nothing. (c): the
sandbox becomes part of code plugins' first release, and the spike comes first.

**Follows from.** O70; [proposal 0001](proposals/0001-plugins.md) §13.8.

**Decision.** (a): later, as an option. Once code plugins have shipped, a spike checks Windows' reduced-rights sandbox
on Windows and under Proton; a plugin's manifest then names what it needs, for the player to allow.

**Owner's words.** "Later, as an option (Recommended)".

## O73

**In-game data for research: EldenNet itself, once Min's engine arrives** · *2026-11-15 · Decided by the owner*

**Question.** The map's spike (S7.9.c), and O48's rule that facts about the game's structures are verified in game,
need data from the running game: where the player is, and which map pieces and resting places the game counts as
found. Where should it come from? **Options:** (a) **DataPiler reads the running game from outside**: a read-only
probe, only while the game runs without anti-cheat, from a closed list of values found by our own scans; (b)
**EldenNet itself, in the game**: its game-access layer records play sessions as numbers, which DataPiler imports, and
may later answer DataPiler's queries on the PC; built with v0.1's spikes, after Min's engine (S8, S10.1); (c) **(b)
brought forward**: a small spike build of the launcher and a recorder before the engine.

**Recommendation.** (c), for (b)'s reasons and sooner: the reads are the code EldenNet's features rely on, its offline
and anti-cheat gates already apply, and nothing opens the game from outside.

**What each answer changes.** (a): a probe in DataPiler with scans and self-tests of its own. (b): nothing now; v0.1's
spike and recording build (S10.1.a) gains a recording DataPiler imports (its DP35). (c): that build moves before S8.

**Follows from.** O48, O53; G27; WHY§94.

**Decision.** (b). EldenNet in the game is built once Min's engine arrives (S8, then v0.1's spikes, S10.1). Its
game-access layer gives the live data: play sessions recorded as numbers only, imported by DataPiler (DP35), and a
local query later if needed. DataPiler never reads the game's memory itself.

**Owner's words.** "hmm so we need something in-game, a more favourable setup would be EldenNet itself communicating
with datapiler to get data, correct?" and "EldenNet in the game: we build this once we get Min's engine."

## O74

**The EldenNet devkit: one reader of the game's data of our own** · *2026-11-15 · Decided by the owner, with the
owner's condition*

**Question.** EldenNet must read the player's own game at run time (the map's tiles and terrain, then text), and the
research reads it through Smithbox's unpacking. Should one reader of our own serve both, as an EldenNet devkit?
**Options:** (a) **the devkit**: a C++ library and a command-line tool, published with EldenNet (MIT), reading
everything from each user's own install and carrying nothing of the game; (b) **the same reader, private** inside
EldenNet, published later; (c) **no**: the research keeps Smithbox, and EldenNet writes its own run-time reader when
the map is built.

**Recommendation.** (a): one reader, tested once, for EldenNet in the game, DataPiler on the PC (its DP35) and, later,
plugin authors, beside the plugin interface's headers and its checker (O68).

**What each answer changes.** (a): a new part of EldenNet, with a design and releases of its own; DataPiler reads
through it. (b): the same code, unpublished. (c): nothing now.

**Follows from.** O48, O53, O68; G27; WHY§56, WHY§89 to WHY§94.

**Decision.** (a), with the owner's condition: the devkit does nothing unless the game is running, and nothing of the
game is shipped.
- It opens the game's files only while the game of the same install is running, and refuses otherwise. It never reads
  or writes the game's memory: it only sees that the game runs, and reads the files on disk.
- It carries nothing of the game: no files, no text, no keys. Archives are read with the keys taken from the user's
  own game when used, never stored or shipped; compression goes through the game's own library, loaded from the game's
  folder and never copied. What it reads stays on the user's PC; research shares carry numbers only, through
  DataPiler's guard.
- First version: what the map needs (the archives, map models, placement files, map textures), then text; the game's
  data tables later. Its first check: that the archives can be read while the game runs (if the game locks them, the
  condition is put to the owner again), and that a file read through it matches Smithbox's copy byte for byte.

**Owner's words.** "One game-data reader of our own: could this be EldenNet devkit?" and "yes we go with devkit, but
without game running it won't do anything, and we still don't ship game related content or files off the game. is
that okay?"

*Later (2026-11-15):* amended by O75. The devkit works with the game closed too, within the safe limits and with
the disclosure of [proposal 0002](proposals/0002-devkit-and-off-game.md) §2.3 and §2.4; the first check reads the
archives with the game closed and, separately, while it runs.

## O75

**The devkit with the game closed, within safe limits and with a disclosure** · *2026-11-15 · Decided by the owner*

**Question.** O74 has the devkit do nothing unless the game is running. That makes every research job start the game,
keeps the launcher from preparing the map before play or checking the game's files after an update, and leaves the
devkit unable to read on the PC at all if the game locks its archives while it runs; as a safeguard it is weak, since
the devkit is open source and other tools unpack the game with it closed. **Options:** (a) **allow it closed, with
limits**: read-only, no bulk export, nothing of the game shipped and no key stored, never the game's memory, and a
notice of safe use; (b) **keep O74's condition**.

**Recommendation.** (a): the real risk, sharing the game's content, is the same with the game running or closed, so the
protection belongs in what the devkit does.

**What each answer changes.** (a): O74's condition is dropped; the launcher can build the map's cache and check an
update before the game starts; DataPiler's reads need no running game. (b): nothing.

**Follows from.** O74; [proposal 0002](proposals/0002-devkit-and-off-game.md) §2.

**Decision.** (a), with a disclosure the owner asked for: the devkit says plainly what safe use is and what we condemn.
Its limits and the disclosure's draft are in proposal 0002 §2.3 and §2.4.

**Owner's words.** "allow it closed with safe limits and disclosure about safe usage and what is condemned (we make
that clear)."

## O76

**How does EldenNet's dashboard work off game?** · *2026-11-15 · Decided by the owner; the recommendation was (a)*

**Question.** The owner asked for EldenNet's dashboard in the browser with the game closed: what EldenNet saved, to look
at, and settings to change, applied when EldenNet next loads ([proposal 0002](proposals/0002-devkit-and-off-game.md)
§3). **Options:** (a) **the launcher serves GraceUI's pages over page data EldenNet writes** at each save point and on
exit, already through the spoiler and privacy rules: read-only, plus the settings; (b) the launcher runs EldenNet's
engine off game to build the pages from the saved files: more complete, heavier, and only once Min's engine is adopted;
(c) settings only, off game.

**Recommendation.** (a): the pages show exactly what the player saw in the game, with nothing to recompute off game.

**What each answer changes.** (a) and (b): GraceUI's G4 widens to off game while the launcher runs, its server runs
outside the game (G29), and the launcher serves the dashboard; (a) adds EldenNet's page data at save points and on
exit. (c): the settings pages only.

**Follows from.** O71; GraceUI G4, G17, G29.

**Decision.** (b). EldenNet's launcher runs EldenNet's engine off game and builds the dashboard's pages from the saved
files, read-only, with the settings (O77). It comes once Min's engine is adopted (S8): the engine runs outside the game
in the launcher, as it will in DataPiler's replay harness (its DP35), reads the game's data through the devkit with the
game closed (O75), and its pages pass the same spoiler and privacy rules as in the game. (a)'s page data is not needed.

**Owner's words.** "Launcher runs the engine off game".

*Later (2026-11-16):* GraceUI's G29 decided (a), as recommended: the launcher serves the dashboard off game through
`grace-serve`, the one server library GraceUI publishes for hosts outside the game, with every rule of GraceUI's §7.2
and invariant 4, on loopback only; the home-network switch and pairing stay in the game at first (ARCH §4.13).

## O77

**Which settings change off game?** · *2026-11-15 · Decided by the owner, as recommended*

**Question.** With the dashboard off game (O76), which settings may be changed there, to apply when EldenNet next loads?
**Options:** (a) **all but a short list that needs the live game**, each setting marked in the settings index (GraceUI
D101), secrets write-only as in the game; (b) a chosen few: model providers and keys, voices, features and pacing; (c)
none: off game is for looking only.

**Recommendation.** (a): the same validator checks a change in or out of the game, so little needs the live game.

**What each answer changes.** (a) and (b): a mark per setting in the settings index; changes written to `settings.toml`
(ARCH §11.5) and shown as applying at the next load. (c): nothing.

**Follows from.** O76; [proposal 0002](proposals/0002-devkit-and-off-game.md) §3.3.

**Decision.** (a). Every setting may be changed off game but a short list that needs the live game, each marked in the
settings index (GraceUI D101). A change is checked by the same validator as in the game, written to `settings.toml` and
applied when EldenNet next loads; secrets stay write-only.

**Owner's words.** "All but a short list (Recommended)".

*Note, 2026-11-22 (GraceUI's D211; WHY§362, §366).* Hotkey bindings are on the short list: they are changed on GraceUI ›
Hotkeys in game only, since a hotkey exists only as a mod's registration there.

## O78

**What do the devkit's browser tools show?** · *2026-11-15 · Decided by the owner; the recommendation was (a)*

**Question.** The owner asked for the devkit's tools in the browser, off game. **Options:** (a) **checks and numbers
only**: a self-test of the install, content plugins checked against the game's ids, research numbers for DataPiler; no
viewers of the game's assets; (b) also viewers of the game's models, textures and text, in the browser, never exported.

**Recommendation.** (a): viewers would make the devkit an asset browser, which O75's limits avoid; Smithbox is there
for viewing.

**What each answer changes.** (a): `eldennet-dk serve` with three tools. (b): viewers as well, and a page in the
disclosure on screenshots and sharing.

**Follows from.** O75; [proposal 0002](proposals/0002-devkit-and-off-game.md) §2.5.

**Decision.** (b). The devkit's browser tools show the game's models, textures and text as well, in the browser and
never exported to files, behind Developer mode (O79). The disclosure (proposal 0002 §2.4) gains a line: the viewers are
for looking at your own copy, and using them to pass the game's assets on, as images, captures or copies, is among what
we condemn.

**Owner's words.** "Also asset viewers".

*Note (2026-12-26).* **The viewer for the game's models is built too**, the last of the viewers (S7.12.k, proposal 0013
§19): characters alone, off game, in the Developer views, drawn in clay in one pose, whole or by piece; nothing is kept
and nothing offered to save. The Quarry session had left it until the owner says yes. **Owner's words** (relayed by the
Quarry session, its QY209): "go for it".

*Note (2026-12-26, later).* **The models get the game's own colours next**, in place of the clay. The reader finds a
piece's material and its pictures in the game's own files, draws as it does today and hands over the drawn tiles alone,
so nothing new leaves it, and the bounds above stand: never exported, nothing kept. A count comes first, through
DataPiler (its DP64, counts alone). **Owner's words** (relayed by the Quarry session, its QY211): "Add colours".

## O79

**Where does the devkit live?** · *2026-11-15 · Decided by the owner, with an addition*

**Question.** **Options:** (a) **a `devkit/` folder in EldenNet's repository**, under EldenNet's design and reasoning
log, with releases of its own; (b) a repository of its own.

**Recommendation.** (a): one design and one log, and no new repository to keep.

**What each answer changes.** (a): EldenNet's repository holds code from the devkit's first version. (b): a new public
repository, with the privacy sweep as its gate.

**Follows from.** O74; [proposal 0002](proposals/0002-devkit-and-off-game.md) §2.6.

**Decision.** (a), with the owner's addition. The devkit's code lives in EldenNet's repository, and the devkit ships as
part of EldenNet, with no releases of its own. The player turns on Developer mode in EldenNet's settings to use its
features: its browser tools and viewers, and its command-line tool. EldenNet's own uses of the reader (the map's
run-time read, names at run time) need no Developer mode. Until EldenNet ships, the owner's DataPiler uses development
builds of the devkit.

**Owner's words.** "Same as EldenNet, and shipped as part of it, in EldenNet, the user can toggle Developer mode to use
its features."

*Later (2026-12-22, WHY§1556):* narrowed for DataPiler. The library that hands it the content of the owner's own files
comes in a package for the owner's PC alone and never in the one for players; the command-line tool in the install stays
as decided, counts and checks only.

## O80

**What does EldenNet adopt from Min's engine?** · *2026-11-15 · Withdrawn the same day (O84)*

**Question.** The engine arrived as a closed DLL (WHY§95). **Options:** (a) **everything it offers that EldenNet
planned to build**: LLM requests and decisions, prompt templates, speech to text, voice detection, text to speech and
model downloads, behind EldenNet's own seams; (b) language models and templates first, speech later; (c) nothing yet:
wait for the content store.

**Recommendation.** (a): it replaces EldenNet's planned LLM client, template engine and speech seams with SkyrimNet's
own behaviour, and EldenNet keeps its context engine, memories, pacing, budgets and deadlines.

**What each answer changes.** (a): ARCH §11 is rewritten around the engine, and DESIGN §13's voice seams name its
backends (S8). (b): the speech seams stay EldenNet's until a later decision. (c): S8 waits.

**Follows from.** O53, O60; [proposal 0003](proposals/0003-adopting-the-engine.md) §2.

*Later (2026-11-15):* withdrawn the same day. The owner chose our own engine (O84), so Min's DLL is not adopted and this
question falls away.

## O81

**Where does the engine run?** · *2026-11-15 · Withdrawn the same day (O84)*

**Question.** The engine blocks for seconds when its services are created or released, calls back on its own threads,
and loads libraries under their upstream names, which another mod's copies could replace inside the game.
**Options:** (a) **in EldenNet's launcher**, out of the game's process, EldenNet's DLL asking it over a local channel;
(b) inside the game's process, as the SDK is designed for.

**Recommendation.** (a): a library's fault cannot take the game down, nothing clashes with other mods, blocking calls
are harmless, and the launcher already runs off game (O70, O71, O76); one local hop per request is small beside a
model's answer.

**What each answer changes.** (a): the launcher becomes EldenNet's AI host, and a local channel joins the DLL to it.
(b): the engine's threads and libraries live in the game's process, with the clash and crash risks in WHY§95.

**Follows from.** O70, O71, O76; [proposal 0003](proposals/0003-adopting-the-engine.md) §3.

*Later (2026-11-15):* withdrawn the same day. The owner chose our own engine (O84), so Min's DLL is not adopted and this
question falls away.

## O82

**Min's online service, fateless.ai?** · *2026-11-15 · Withdrawn the same day (O84)*

**Question.** The engine can sign the player in to fateless.ai, for Fateless's models and cloud speech, paid for by the
player. **Options:** (a) **an opt-in provider, off by default**, basic scope only; (b) not in v1; (c) offered by
default. Whatever the answer, EldenNet never creates the engine's telemetry service, and never sends a game file's
voice to be cloned (O74, O75).

**Recommendation.** (a): players who want Min's service can choose it, as they choose any provider; nothing reaches it
unless they do.

**What each answer changes.** (a): a provider row in the settings and a sign-in through the engine's device flow. (b)
and (c): none, or that row on by default.

**Follows from.** O74, O75; [proposal 0003](proposals/0003-adopting-the-engine.md) §4.

*Later (2026-11-15):* withdrawn the same day. The owner chose our own engine (O84), so Min's DLL is not adopted and this
question falls away.

## O83

**How do API keys reach the engine?** · *2026-11-15 · Withdrawn the same day (O84)*

**Question.** EldenNet keeps keys in `secrets.toml` (DESIGN §11.4); the engine takes them only from a plain-text
provider file it rewrites at each load. **Options:** (a) **EldenNet writes the engine's provider file from
`secrets.toml`** at each start, in a folder only the player's Windows account can read, never logged or shown, while
the owner asks Min for keys in memory; (b) keyless routes only (local servers, and Fateless if O82 allows it) until
Min adds that.

**Recommendation.** (a): the file sits beside `secrets.toml` with the same protection, so nothing is weaker than
today's design, and players keep every provider.

**What each answer changes.** (a): a second file with keys in the player's folder, written by EldenNet. (b): only keyless
providers until then.

**Follows from.** DESIGN §11.4; [proposal 0003](proposals/0003-adopting-the-engine.md) §5.

*Later (2026-11-15):* withdrawn the same day. The owner chose our own engine (O84), so Min's DLL is not adopted and this
question falls away.

## O84

**EldenNet's own engine, on SkyrimNet's logic** · *2026-11-15 · Decided by the owner, as recommended*

**Question.** Min's engine arrived as a closed DLL that may not be modified (WHY§95), with telemetry built in. Build
EldenNet on it, or on an engine of its own? **Options:** (a) **our own engine**: MIT, in EldenNet's repository, in
C++ (O60), on open libraries (inja for templates; later whisper.cpp, ggml and ONNX Runtime for speech), following
SkyrimNet's proven logic and structure, not its prompts; no telemetry; keys passed from `secrets.toml` in memory;
(b) Min's DLL, as proposal 0003 set out (O80 to O83); (c) decide later.

**Recommendation.** (a): v1 is text first (DESIGN §0 item 14), so it needs only a model client, decision calls and
templates, which ARCH §11 had already designed; the engine stays open, testable and free of telemetry, and speech is
decided at v1.5.

**What each answer changes.** (a): S8 builds our own engine (about 3 to 5 weeks for the model client, decisions and
templates, EST); proposal 0003's O80 to O83 are withdrawn; Min's DLL is neither used nor shipped. (b): proposal 0003.
(c): S8 waits.

**Follows from.** O53, O60; WHY§95; [proposal 0003](proposals/0003-adopting-the-engine.md).

**Decision.** (a). EldenNet builds its own engine, MIT, in C++, on open libraries, following SkyrimNet's proven logic
and structure (its template rules, job slots, decisions, bios' shape, memories' logic) and not its prompts. No
telemetry. SkyrimNet's design is credited; Min is told, and asked whether source access is planned.

**Owner's words.** "wouldn't it be better if we just build EldenNet on our own dll? this unmodifiable dll seems like a
serious limitation, I also don't want the telemetry part.", "I am not really interested in using SN prompts, just the
logic and structure that is proven to work." and "Our own engine (Recommended)".

## O85

**A follower system?** · *2026-11-15 · Decided by the owner 2026-11-16, as recommended*

**Question.** The owner suggested a follower system, where parts of a bio such as skills matter once an NPC joins the
Tarnished (O46's Later note). v1 is dialogue only, and Elden Ring's own summons already fight beside the Tarnished.
**Options:** (a) **later, after v1.0, when actions open**: characters who travel with the Tarnished, on the companion
layer every bio carries from v1.0, first used by the game's own summons ([proposal 0004](proposals/0004-character-bio.md)
§3.3); (b) designed now, for a v1 release; (c) none: summons only.

**Recommendation.** (a): following needs actions (DESIGN O31 to O42), which are later-version seams; the bio is ready
for it from v1.0.

**What each answer changes.** (a): the companion layer in O46's bio; a design for followers after v1.0. (b): actions
brought into a v1 release. (c): the companion layer serves summons only.

**Follows from.** O42, O46; [proposal 0004](proposals/0004-character-bio.md) §3.3.

**Decision.** (a). Followers, characters who travel with the Tarnished, come after v1.0, when actions open; every bio
carries the companion layer from v1.0, first used by the game's own summons, so followers need no change to it.

**Owner's words.** "O46 and O85 as recommended".

## O86

**Spoilers by grounding alone** · *2026-11-15 · Decided by the owner, as recommended*

**Question.** O36 made positive grounding the way spoilers are kept, and the design kept deterministic guards beside it:
per-character locked-term sets (`Locked(C)`, `Locked(P)`), an output lock that checks every line, reveal terms and
tells, spoiler lints at eight fixture states (PL7), a second reader's reveal list, and a fallback ladder; proposal 0004
§8 added mechanical checks against locked terms. The owner: the playthrough system tracks the world's, the NPCs' and the
quests' states, so each prompt says exactly what the NPC knows, what it is doing and its own part in its quest at that
stage. **Options:** (a) **grounding only, simple**: the playthrough state is the one mechanism, in every prompt and
every memory, diary and lived-layer job; stage texts reviewed when written; a few test questions per character check
the model's own knowledge of the game, and a model that leaks is replaced, or a light check turned on then; the output
lock, locked-term sets, tells, reveal lists and fallback ladder dropped, and 0004's mechanical checks a review step;
(b) (a) plus a cheap per-line check for a short list of major-twist words per questline, the line replaced by an
in-character deflection on a hit; (c) the current guards kept.

**Recommendation.** (a): what our prompts hold is safe by construction; what remains is the model's own knowledge of
Elden Ring, which test questions measure and model choice answers, without filters in the runtime.

**What each answer changes.** (a): DESIGN §7.7, §7.8, §8.1, §10.4, §16.2 to §18, ARCH §11.6 and §12.1, MEM §7, NPC §4.7,
§4.8 and §11, and the tests lose the guards; a character's name stays out of its own prompt fields until the game shows
it; GraceUI's SP2 lock filter is re-cut. (b): (a) plus one list and one check. (c): nothing.

**Follows from.** O36, O45, O51; [proposal 0004](proposals/0004-character-bio.md) §8; WHY§98.

**Decision.** (a). The playthrough state is the one spoiler mechanism. Folded by roadmap S7.13.b.

**Owner's words.** "the playthrough system will track world state, NPC states, quest states, etc. so our system will
tell the LLM in prompt what each NPC is exactly supposed to know, what it's currently doing, and it's own part in the
quest (not necessarily what the player needs to do, but for example what it asks of the player at that stage in the
quest). so we shouldn't need a very complex and strict spoiler prevention system." and "Grounding only, simple
(Recommended)".

## O87

**The interactive showcase of the menu, built from page data** · *2026-11-16 · Decided by the owner, as recommended*

**Question.** GraceUI's G13 (2026-11-08): the owner asked for an interactive showcase of the menu, a page to click
through in the browser beside the static showcase, and chose to wait for Min's blueprint before deciding how it is
built; the same day it became EldenNet's, not GraceUI's (G13's later change). The blueprint came as a closed engine with
no UI (WHY§95), EldenNet builds its own (O84), and G19 keeps SkyrimNet-derived material out of GraceUI, so the question
is asked again, here. **Options:** (a) **from page data**: the menu's page descriptions written now as data, with
invented sample data, drawn by a small renderer of the shared components into one self-contained page, tested in a
headless browser (no request outside the page, every page at two widths, no script error, no name of the game's
characters or places, the spoiler and privacy rules, contrast), published privately and linked from the static showcase;
(b) the real web app now, against test data; (c) the static mock made clickable by hand; (d) keep waiting until the real
menu exists.

**Recommendation.** (a): the page descriptions are the one source of the pages (GraceUI's §2.5), and they and the sample
data carry over into the real menu whatever its code becomes; since G20 (2026-11-16) EldenNet's pages live in EldenNet,
which is where they are written. *What (a) gives up:* a renderer that the real browser view replaces later.

**Decision.** (a). Built in EldenNet (roadmap S7.7.b); G13's checks stand.

**Owner's words.** "From page data (Recommended)", asked how the interactive showcase should be built now that Min's
blueprint turned out to have no UI.

**Follows from.** GraceUI's G13, G19 and G20; O84; WHY§95.

*Later (2026-12-06):* still from page data, but drawn by GraceUI's real browser view, not a small renderer of
EldenNet's: GraceUI builds a showcase mode of its view (Grace's GR5) that reads EldenNet's page data and invented sample
data into one private page, with G13's checks. What (a) gave up, a renderer to replace later, is no longer given up.
The page data and samples stay EldenNet's (G20); only the drawing moved (WHY§1087).

## O88

**Cloud by default, and a provider for every use** · *2026-11-16 · Decided by the owner*

**Question.** The owner, after the first runs on Windows (WHY§108): "our default should be cloud, but we should also add
providers for each model we use (dialogue, actions, vision, etc.)". The design ships one cloud preset (`cloud-budget`,
on OpenRouter, ARCH §11.4), its wizard asks for "a cloud key, or a local probe" (DESIGN §11.5), and the built engine
already lets a slot name its own provider (`provider` and `fallback_provider` in `[slots.*]`, ARCH §11.1); but a preset
has one provider, and Settings shows none per slot. Left to ask: which cloud provider the default preset is for.
**Options:** (a) **both, OpenRouter first**: a preset for OpenRouter and one for NanoGPT, the wizard picking by the key
it is given and offering OpenRouter first; (b) OpenRouter only; (c) NanoGPT only.

**Recommendation.** (a): players with either key start at once. *What it gives up:* two model lists to keep current
(ER06 §6).

**Decision.** Cloud is the default, and every use has a provider of its own. (1) Every slot (dialogue, call-outs
`bark_live`, pools `bark_pool`, memory, profile drafts `draft`, decisions, the self-test) names its provider, model and
fallback, a provider being an endpoint with its own key; a preset may name several providers; Settings › AI shows one
row per slot, each "same as dialogue" until changed. (2) Slots reserved now for later uses, so the files and the page
keep their shape when those arrive: `actions` (NPC actions, after v1, O31 to O42) and `vision` (a later feature that
lets an NPC see the screen; none is designed yet). (3) Two cloud presets ship, OpenRouter's and NanoGPT's, as (a): the
wizard leads with a cloud key, picks the preset by the key's provider and offers OpenRouter first; a local server stays
one choice away. Each preset's models are measured before they ship: the decisions slot needs a first token within 1.5
s, which DeepSeek V3.2 through NanoGPT missed (WHY§108).

**Owner's words.** "our default should be cloud, but we should also add providers for each model we use (dialogue,
actions, vision, etc.)"; then, asked which cloud provider the default should ship for: "Both, OpenRouter first
(Recommended)".

**Amended 2026-12-24 (O248).** A use names its provider, and nothing more is asked of the player: the model's name is
optional and the pages' rows for a fallback go. The uses shown are five.

**Follows from.** O84; ARCH §11.1 and §11.4; DESIGN §11.5; WHY§108. Folded by roadmap S8.1.n.

## O89

**The derivation round: how the game-access layer's facts are found for the owner's build** · *2026-11-16 ·
Decided by the owner, with DataPiler taking part*

**Question.** The game-access layer needs facts about the owner's build of the game: five code patterns, the FD4
singleton idiom, the name layout, `register_task` and how it is called, the task's group and object shape, and two
singletons still to confirm. ARCH §6.2 says they come "from our own derivation in S0-A", and the design fixes the
rules (leads say what to look for, never the bytes; every pattern has a derivation note in our own words; `lead`
layouts run in development builds only: ARCH §6.3, DESIGN §4.2, O27, O48). It does not say how the derivation is done,
by whom, or how its results reach the repository. No agent ever sees the game, so it runs on the owner's PC (the plan
for roadmap S10.1.a, 2026-11-16). What leaves the PC is numbers, offsets and short patterns with their addresses
wildcarded: never a code dump, text, a param or a path (O75).
**Options:** (a) **two reviewed rounds with our own tools**: R0, offline, the engine's `probe-exe --derive` on the
game's executable with the game closed (about 5 minutes), returning the fingerprint, offsets, counts and candidate
patterns of at most 64 bytes; then R1, one probe session built from R0's reviewed drafts, which registers EldenNet's
task once at the title screen with no save loaded and confirms the rest (about 30 minutes). An agent reviews each
returned file and writes the derivation notes before anything is relied on, and nothing is confirmed until S0-A and
the self-tests pass; (b) one session that derives and registers at once: faster, but the first call into the game
rests on a derivation nobody has reviewed; (c) the owner derives by hand with a disassembler: hours of specialist work,
again at every patch.

**Recommendation.** (a): a review comes before EldenNet's one call into the game, it costs the owner about 45 minutes,
and the same tools serve every patch (ARCH §6.10). *What it gives up:* two round trips instead of one.

**Decision.** (a), with DataPiler taking part, as the owner asked: two reviewed rounds on the owner's PC.
(1) R0, offline, with the game closed: a DataPiler job runs EldenNet's devkit tool (`probe-exe --derive`) on the
game's executable, checks that the result holds only numbers, offsets and wildcarded patterns of at most 64 bytes (no
code dump, text, param or path), and packs it for the owner to send (DataPiler DP36). DataPiler reads only the file,
never the game's memory (O73). (2) R1, in game: one probe session from EldenNet's launcher, built from R0's reviewed
drafts, registering EldenNet's task once at the title screen with no save loaded; only EldenNet reads the game's memory
(O73). (3) An agent reviews each returned file and writes its derivation notes (ARCH §6.3) before anything is relied
on, and nothing is `confirmed` until S0-A and the self-tests pass. (4) Then DataPiler imports R1's numbers and compares
the param and text ids and counts that EldenNet read in game with what Smithbox reads from the files, numbers only: a
second, independent source for the self-tests and for S2 (O48: Smithbox's labels are never facts, only numbers from
the owner's own data).

**Owner's words.** First: "can this be done by datapiler? or could it be part of it? perhaps we could add this and
then also a feature to analyse presence of data in smithbox as well to compare."; then, asked to confirm R0 as a
DataPiler job, R1 from EldenNet's launcher and the comparison with Smithbox: "Yes, DataPiler + Smithbox check
(Recommended)".

**Follows from.** ARCH §6.2, §6.3 and §6.10; DESIGN §4.2 and §16.1 (S0-A); O27, O48, O73 to O75, O84. Roadmap
S10.1.f, S7.11.h and i.

*Later (2026-11-17):* as built and run, three consequences differ from the question's picture, and the design now
says so (ARCH §6.2, §6.10, §4.14; roadmap S10.1.h). (1) R0 took three runs on 2.7.2.0 (R0, R0b, R0c), its reader and
its FD4 finder fixed between them, and showed that some facts can only come from the game: the FD4 class names are
written at run time, `register_task` has no candidate in the file, and one static has no RTTI (WHY§171, §180 to §189;
`docs/ops/probes/`). (2) So R1 is not built from R0's drafts alone: it derives again over the live image, and makes
its one call only where that agrees with what R0's review put in `gal/` (the gate, the FD4 idiom byte for byte, the
task group's index), at the owner's Mark at the title with no save loaded, the launcher's development Mark of O90
(WHY§193, §198, §199). (3) A short offline step follows R1: once reviewed, the statics' slots it found have their
patterns cut from the file (`probe-exe --static`), and the layout's fields are searched by invariant in a later
in-game run. Steps (3) and (4) of the decision are unchanged.

*2026-11-21, by O102 (a):* the patterns this entry let leave the owner's PC (at most 64 bytes, addresses wildcarded) are
withdrawn: `gal/` holds no bytes from the game, only shapes in our own grammar, numbers and digests (proposal 0005).
The one pattern in `gal/patterns.toml` is retired when its shape passes the same tests.

*2026-11-22, by O106:* R1 is retired. R0 stays as Lodestar's `lodestar find`; R1's package, the DLL's R1 probe mode
and the launcher's `--probe` are removed from the engine, and what R1 found stays in the log and in `docs/ops/probes/`.

## O90

**Spikes before GraceUI's host** · *2026-11-16 · Decided by the owner, as recommended*

**Question.** Roadmap S10.1.c runs S1 (perception), S2 (text), S6's core flags and S7 (combat) on GraceUI's 0.1 Host,
but only S0-E needs GraceUI's hooks. S6 and S7 need a Mark, the owner's key press when something happens in game, so
that the recording can be checked against it; the design puts the Mark on F11, which draws through GraceUI.
**Options:** (a) wait for GraceUI's host; (b) run S1 and S2 without GraceUI once S0 passes, and S6 and S7 when
GraceUI's Mark exists; (c) as (b), plus a development Mark in the launcher: a system hotkey (Pause) registered outside
the game, with no hook, stamped on the recording's clock, and retired when GraceUI's Mark arrives.

**Recommendation.** (c): GraceUI's host leaves the spikes' critical path. *What it gives up:* a temporary hotkey path
in the development launcher until GraceUI's Mark replaces it.

**Decision.** (c): S1 and S2 run without GraceUI once S0 passes; S6 and S7 use a development Mark in the launcher, a
system hotkey (Pause) registered outside the game with no hook, stamped on the recording's clock, and retired when
GraceUI's Mark arrives. S0-E's present-hook half stays on GraceUI's 0.1 Host (roadmap S10.1.c and g).

**Owner's words.** "No, add a launcher Mark (Recommended)".

**Follows from.** DESIGN §14 and §16.1; roadmap S10.1.c and S10.4; GraceUI's G15.

*Later (2026-11-17):* built as decided, behind the launcher's `--console` (ARCH §4.14), and given one more use: R1's
one call into the game waits for the first Mark, the owner's Pause at the title with no save loaded, since before the
task is registered nothing EldenNet reads on its init thread can tell the title (O89; WHY§193). DESIGN §14 and §16.1
now say so.

*Later (2026-11-20):* as built with GraceUI's connect (the first in-game build's part 12; WHY§217, §230), GraceUI's
Mark is on Pause, not F11 (F11 opens the debug view): EldenNet registers Pause as one of its GraceUI hotkeys, and once
it is bound the launcher lets its own Pause go and hands the Marks over through the watch block, one writer at a
time. The launcher's Mark is not retired: it stays the fallback wherever GraceUI cannot take it, without GraceUI (R1
among such runs) or when another mod's GraceUI hotkey holds Pause. ARCH §4.14, DESIGN §14 and §16.1 and MEM §6.3 say
so.

## O91

**When S0's third-party rows run** · *2026-11-16 · Decided by the owner, as recommended*

**Question.** DESIGN §16.1's S0 spikes include runs beside other software: me3 with `disable_arxan` (in the owner's own
profile; O47), Seamless Co-op with a partner, Reforged, a crash reporter that installs a vectored handler, and Proton.
They need the owner's own copies, a second player and about 60 launches by hand.
**Options:** (a) run them all now; (b) run now what EldenNet's build drives by itself (early and late load, and our
own stand-in DLL with a vectored handler), and each third-party row as the owner can; a row not run moves to v0.1's
compatibility rows (roadmap S10.3.b), which still block v0.1; (c) leave them to v0.6.

**Recommendation.** (b): the first runs need no third-party install, and nothing is skipped: Seamless Co-op with a
partner stays required before v0.1. *What it gives up:* the first S0 results come without the third-party rows.

**Decision.** (b): the first S0 runs cover what EldenNet's build drives by itself (early and late load, and our own
stand-in DLL with a vectored handler), and each third-party row runs as the owner can. A row not run moves to v0.1's
compatibility rows (roadmap S10.3.b), which still block v0.1, Seamless Co-op with a partner among them.

**Owner's words.** "As you can (Recommended)".

**Follows from.** DESIGN §16.1 (S0-A, S0-C, S0-D) and §16.3; roadmap S10.3.b; O47.

## O92

**How R1 names the FD4 singletons** · *2026-11-17 · Decided by the owner, as recommended*

**Question.** R1's second run (WHY§207) showed that the game's 217 FD4 class objects hold no names in its image: their
words point outside it, to the heap, so the name layout ARCH §6.2 expects cannot be read from the image alone, and R1
cannot name the singletons it needs (CSTask's instance first). Which route should the probe take?
**Options:** (a) the instances' RTTI: for each singleton already created, one guarded 8-byte read of its instance's
first word (its vtable), named by the class the image's RTTI gives, which EldenNet already walks; a lead names the
static whose class is its name or its name with Imp; (b) follow the class objects' heap pointers one level to the names
the game stores there, an internal layout not yet known; (c) call each singleton's getter at the title screen, game
code beyond the one registration call (ARCH's fallback).

**Recommendation.** (a): one guarded read per singleton, on a structure the compiler fixes (MSVC's RTTI), with no game
code called. *What it gives up:* a singleton not yet created at the title screen stays unnamed until it is.

**Decision.** (a), from package 0.1.0-spike.4: in game, singletons the class objects leave unnamed are named by their
instances' RTTI; the read is the crash-guarded copy under ARCH §6.5's plausibility rules, made on T1 before any call
(a vtable pointer does not change while its object lives); nothing but counts and the leads' slots is written.

**Owner's words.** "RTTI of instances (Recommended)".

**Follows from.** O89; ARCH §6.2, §6.5; WHY§206, WHY§207.

## O93

**EldenNet's in-game text at GraceUI's larger default size** · *2026-11-20 · Decided by the owner, as recommended*

**Question.** At the owner's request in the look review (S11.2.d), GraceUI's `ui.scale` now defaults to 1.25, not 1.0
(GraceUI's D177). EldenNet's in-game text follows that one setting: NPC §10.7's `ui_scale = (H / 1080) × ui.scale`.
So, unchanged, the subtitles, the chat box and the call-out box would be a quarter larger than designed by default.
Should EldenNet's text grow with the menu's default?
**Options:** (a) keep EldenNet's sizes as designed at the new default, dividing by 1.25, so that only the menu is larger
by default while a change of the setting still scales both; (b) let EldenNet's text grow with the menu's default.

**Recommendation.** (a): the owner asked for a larger menu, and EldenNet's sizes (NPC §10's layout table) were chosen
for the game's own look at 1080p.

**Decision.** (a). EldenNet's sizes are those of NPC's layout table at `ui.scale` equal to GraceUI's default:
`ui_scale = (H / 1080) × ui.scale / 1.25`, with 1.25 taken as GraceUI's default (the default the connect reports, or
1.25 when it reports none). GraceUI's other first-run defaults (G6's 1.35 on a Steam Deck) scale EldenNet's text
with the menu, as any change of the setting does.

**Owner's words.** "Keep text as designed (Recommended)".

**Follows from.** GraceUI's D177, G6; NPC §10.7; S11.2.d.

## O94

**The talk key: one key on the keyboard, T by default** · *2026-11-21 · Decided by the owner*

**Question.** The design left the talk key's default to spike S4, from keys the game's default layout leaves free
(candidate `T`, NPC §5.1), and a pad opens the chat box with a two-button gesture (NPC §5.6; GraceUI's proposal
0005). Asked what the pad gesture was, the owner asked that the keyboard keep a single key.
**Options:** (a) one key with no modifier, `T` by default, rebindable; S4 checks in game that the default layout
leaves it free, and if it does not, the default becomes another single key S4 finds free, by a dated note here;
(b) leave the default to S4 as before, a chord allowed.

**Recommendation.** (a). No published default PC layout binds `T` (WHY§277), and `T` sits in the same place on
QWERTY, QWERTZ and AZERTY keyboards.

**Decision.** (a). The talk key is one key on the keyboard, `T` by default, rebindable in Settings › Hotkeys and
masked from the game as NPC §5.1 says. The pad's gesture is for a pad only and never replaces it. S4 (roadmap
S11.1.a) checks in game that `T` does nothing in the default layout.

**Owner's words.** "I still want a simple 1 key hotkey for EldenNet default key map if possible (double check the
default Elden Ring key map is left free) for PC (keyboard and mouse)."

**Follows from.** NPC §5.1, §5.6; DESIGN §8.1; O11; WHY§277; S11.1.a.

*Note, 2026-11-22 (GraceUI's G37, the owner's choice; WHY§362).* The talk key is rebound on GraceUI › Hotkeys, not in
EldenNet's Settings › Hotkeys: `hotkeys.talk` stops being an EldenNet setting and becomes the default EldenNet
registers, `T` as before. The call-out names the key as the player bound it (GraceUI's ABI 1.4).

*Note, 2026-11-28 (O152).* The default talk key becomes `V`: `T` sorts items in the game's menus (WHY§706).

## O95

**EldenNet's first pages: the lamp, the version labels, the greyed words and the wording** · *2026-11-21 · Decided by
the owner, as recommended*

**Question.** The first two slices of EldenNet's pages (S11.4.a) left five choices to the owner, put on a decisions page
with pictures of both views (the Grace session's "Decisions in pictures"): (1) the lamp while EldenNet starts; (2) the
lamp's tones; (3) which increment the AI pages are labelled while EldenNet is 0.1; (4) the words on a greyed page; (5)
the draft words of Home, System, Settings › Developer and the AI pages, the eight empty-state texts among them.
**Options:** (1) (a) no lamp until EldenNet has a state, Home's card saying "Starting" and its step, or (b) a Starting
lamp of its own; (2) Ready moss, Reduced and Observing ember, Paused and Dormant glint, Inactive rot, or others; (3) (a)
the increment a build carries, so the AI pages say 0.2 now, or (b) everything 0.1 until v0.2 is released; (4) (a) one
form everywhere, in en-core's banner words ("EldenNet inactive: …"), or (b) PAGES' separate form ("EldenNet is
inactive: reason"); (5) accept, or change words.

**Recommendation.** (1) (a); (2) the tones listed, which measure 6.0 to 8.2:1 on their ground (WHY§279); (3) (a); (4)
(a); (5) accept.

**Decision.** All as recommended. Under (4), the AI pages' Now card, which still says "EldenNet is inactive, so it calls
no model", takes the banner's form in the next slice. The same words approved GraceUI's proposal 0005 (the pad gesture
of NPC §5.6) and its proposal 0007 (G34: row actions, live pickers, row keys and small forms), which GraceUI records.

**Owner's words.** "I am fine with everything you and grace done so far, so that's approved."

**Follows from.** S11.4.a; PAGES §4.4, §4.8; GraceUI's invariant 13; WHY§266 to §279.

## O96

**A System One provider for the decisions job** · *2026-11-21 · Decided by the owner, as recommended*

**Question.** The owner asked: "will you also add chat/completions or systemone selection for providers that could use
decision models?" EldenNet's decision calls (ARCH §11.8) go over chat completions to any model: code builds the
options, the reply is held to an enum schema or read by meaning, and a rules fallback stands behind every call.
SkyrimNet lets each provider choose an API style (Chat Completions, Decisions or System One) and sends its typed
decisions to a classifier, TypeSafe's Jev, which answers with an option and its probabilities rather than prose (SN01
§6.1, SN07). System One is a published protocol (`POST /v1/systemone`), offered by OpenRouter (its Decisions and
System One APIs) and by Ollama from 0.35 (WHY§280).
**Options:** (a) an `api_style` per provider, `chat` (the default) or `system_one`, used by the `decisions` job alone:
en-llm renders a DecisionCall (Choice, YesNo) as System One's typed question, with our own client written from the
published protocol (O84); a chat-format decision and then the rules stand behind it; built with the first decision task
(the next speaker, NPC §9.7), tested against Ollama locally and against OpenRouter with the owner's key, and a preset
may name Jev for `decisions`; (b) as (a), after v1.0; (c) chat completions only, as now.

**Recommendation.** (a). It is one more wire format in en-llm, not a new path: code still builds the options, and the
rules still stand behind every call. A classifier answers in a fraction of a second with probabilities, which suits a
pick made while the player waits, and it is reachable on the OpenRouter key the default preset already uses. One
provider calls Jev experimental, so chat stays the default and the fallback.

**Decision.** (a). A provider has an `api_style`, `chat` (the default) or `system_one`, which only the `decisions`
job uses. A DecisionCall goes to a `system_one` provider as System One's typed question, through our own client written
from the published protocol; on a failed, refused or late call it goes once as a chat-format decision to the slot's
fallback model, and then the rules pick, as for every decision. Built with the decisions slot (S13.2.h).

**Owner's words.** "O96: a"

**Follows from.** ARCH §11.1, §11.8; DESIGN §11.2; O84, O88; SN01 §6.1; WHY§280.

## O97

**A decision for whom the player addressed** · *2026-11-21 · Decided by the owner, an option of their own*

**Question.** The owner asked whether EldenNet will include the decision job "for target selection that SkyrimNet has".
SkyrimNet asks its decisions model whom the player addressed (`player_dialogue_target_selector`) and who speaks next
(`dialogue_speaker_selector`, with "none" among the options), each falling back to a chat prompt (SN07). EldenNet has
the second: the `decisions` job picks the next speaker at a shared place, silence always offered (NPC §9.7). The first
it settles by rules: the talk key's target order (active talk, lock-on, the forward cone, the nearest; NPC §5.1), shown
in the hint before the player types, and while a conversation is open the other personas overhear but never answer
(NPC §9.4).
**Options:** (a) the rules in v1, and a "who was addressed" decision once more than one persona may answer a line of the
player's (a later version); (b) in v1, as a tie-breaker only, when two candidates stand equally for the hint; (c) in v1,
for every typed line heard by more than one persona, which may hand the line to a persona other than the one in the
header.

**Recommendation.** (a). The player sees whom they speak to before typing, the box opens in under 50 ms with no model
call, and a line never goes to someone the header did not name. The hint's 500 ms lead already settles near-ties.

**Decision.** A fourth option, the owner's own: in v1, decision calls choose the addressee, both of the player's lines
and of NPC-to-NPC lines, as SkyrimNet's target selectors do. It replaces NPC §9.2's rule that the addressee is code's,
never the model's choice. How it applies, by the design's rules for every decision (ARCH §11.8):
- **The player's line.** The talk key still opens the box on its rules' target, named in the header before the player
  types (NPC §5.1). When the sent line is heard by two or more personas or characters that may answer, a decision
  picks whom it addresses among them; the header's target is the rules' pick and the fallback. A pick other than the
  header's target retargets the box (the header names the new addressee), and only the addressee answers. With one
  who may answer there is no call.
- **NPC-to-NPC lines.** The next-speaker decision (NPC §9.2) picks a speaker and whom they address together, from pairs
  code builds (each eligible speaker with each legal addressee present: another NPC, the Tarnished, or no one), and
  silence, always offered. The motive's own speaker and addressee are the rules' pick and the fallback.
- **Always:** code builds the options under neutral labels, the model only picks one, and the rules stand behind every
  call; at most 12 options; no call with one option. Built with the decisions slot (S13.2.h), on the CI fixtures first.

**Owner's words.** "O97: add decision job in v1 for both player and NPC to NPC target selector."

**Follows from.** NPC §5.1, §9.4, §9.7; ARCH §11.8; SN02 §13.2; SN07.

## O98

**A model server on another PC of the home network** · *2026-11-21 · Decided by the owner, as recommended*

**Question.** AI › Providers' form (S11.4.a, third slice) takes a provider of the player's own by a name and a base URL.
ARCH says no key crosses a network in clear text, and EldenNet probes only this PC (127.0.0.1) for local servers; it
says nothing of a server on another PC of the home network, such as Ollama or LM Studio on a second machine. The form
now allows `http://` to this PC alone and refuses it to any other host, a private address included; anything else
needs `https://`. Should a player be able to add a server on another PC of their home network?
**Options:** (a) yes: `http://` to a literal private address (RFC 1918, or fc00::/7 for IPv6), never a name, with no key
on its row (a key needs `https://` or this PC), and still never probed, only added by the player; (b) as (a), and a key
allowed too, sent in clear text on the home network; (c) no: `http://` to this PC only, any other server over `https://`.

**Recommendation.** (a). A second PC serving a model is a common set-up, and a server on the home network rarely needs
a key; keeping keys off clear text keeps ARCH's rule whole. A literal address, not a name, means a name that resolves to
a public host cannot pass as a home server.

**Decision.** (a). AI › Providers' form and the providers file accept `http://` to a literal private address (RFC 1918,
or fc00::/7) as a server on the home network, never a host name; such a provider takes no key (its row refuses one, and
the file refuses a `key_ref` on it), and it is never probed, only added by the player. Built in the third pages slice
(S11.4.a).

**Owner's words.** "O98: a"

**Follows from.** ARCH §11.1, §11.5; PAGES §4.6.2, §4.9; S11.4.a.

## O99

**The AI pages' fifth slice: its eleven readings** · *2026-11-21 · Decided by the owner, as written*

**Question.** The fifth pages slice (S11.4.a; WHY§300) made AI › Models one card per job on GraceUI 0.2.12 (G36 (a))
and left eleven readings in its notes for the owner: the GraceUI floor at 0.2.12 (Q1); GraceUI asked to pace a page's
subscriptions (Q2); a job's state words and tones, "Ready" before any call has answered and "No key yet" in glint (Q3);
a fallback from the preset changed but never removed in v0.2 (Q4); no fallback for a job that borrows Conversation's
models (Q5); a job's reset clearing its whole table, a fallback's reset the fallback alone (Q6); the changed mark by
what the job's table gives (Q7); "Same as Conversation" as the first line of a borrowing card (Q8); no overview table,
the cards open (Q9); the cards' words (Q10); a fallback counting as a provider's use for Remove (Q11).
**Options:** accept them as written, or change any of them.

**Recommendation.** Accept as written, each as its notes recommend.

**Decision.** All eleven as written, as built in the fifth slice (engine feat/engine b05fda5).

**Owner's words.** "Choices for you (or reply “accept as written”): accept as written"

**Follows from.** PAGES §4.6.2, §4.5; ARCH §11.2, §11.4; G36; S11.4.a; WHY§297, WHY§300.

## O100

**Where EldenNet's per-frame reading runs, now that R1's route to a game task needs deeper reading of the game's code** · *2026-11-21 · Decided by the owner: an option of their own*

**Question.** EldenNet's design runs its reading of the game (the world snapshot, Augur's events) in a task of its own
that the game calls every frame, registered by one call into the game's code (ARCH §6, DESIGN §16.1; O89 to O91). Twelve
R1 runs showed that the function R0c derived for that call removes a task rather than adding one (WHY§302); the likely
registration is its sibling, but reaching it safely means reading the game's task system more deeply still. On
2026-11-21 the build of spike.13, which was to do that reading, stopped: a safety classifier blocked a subagent's output
while it was writing out decoded game code from run 12's report (WHY§303). How should EldenNet go on?
**Options:**
(a) keep the game-task route: continue spike.13 as briefed (the sibling's chain read in depth, and one call to it only
when it is shown to add), accepting that the same kind of work may be stopped again;
(b) read without a game task: EldenNet's own thread reads the game at a fixed rate (about 10 a second) through the
guarded copies R1 already uses, with checks against torn reads (a value read twice, or a sequence word), and EldenNet
makes no call into the game's code at all; the present thread still only draws (GraceUI's invariant 10);
(c) pause the in-game build and go on with the work that needs no game (pages, prompts, content, the engine off game)
until the route is chosen.

**Recommendation.** (b). Across twelve runs the probe's guarded reads from its own thread made no fault, and they
already read everything a snapshot needs. Dropping the call removes the one place where EldenNet runs the game's code,
so EldenNet becomes read-only towards the game, as GraceUI already is. The cost: reads are not in step with the game's
frame, so a value can be read mid-update, which the double read or a sequence check catches, and events are timed to
the reading rate rather than the frame; neither matters for a dialogue-only v1. The R1 work done stays useful: the
derivation, the singletons, the checks and the crash watcher carry over, and the game-task route can be taken up again
later if a feature needs the game's thread.

**Decision.** The owner's own option, after asking what the per-frame calls and the call into the game are for and
whether SkyrimNet does the same with Skyrim (it does, through SKSE's task queue, its event sources and CommonLib's
addresses): EldenNet builds **its own address library for Elden Ring**, as SKSE and its Address Library do for Skyrim,
as a part of EldenNet and not a separate project, and the work goes to a session of its own on a larger model, at high
effort, named **Lodestar** (roadmap S10.1.k; handover-2026-11-21). Lodestar's first piece is a proposal (0005) that
puts its own questions to the owner, among them how v1's per-frame reading runs ((a) to (c) above stay as input). The
rules that bind R1 bind Lodestar too: O47 and O48, facts verified independently, nothing of the game in any file, and
no work that a safety system has stopped worked around (WHY§303).

**Owner's words.** "then we should delegate this job to a bigger model that will create our own game address library,
such as what SKSE and address library does for Skyrim. This will still be EldenNet's part, not separate."

**Follows from.** O49, O89 to O91; ARCH §2, §6; DESIGN §2.1, §16.1; WHY§289 to §303; S10.1.f, S10.1.k.

## O101

**Where v1's per-frame reading runs** · *2026-11-21 · Decided by the owner, as recommended*

**Question.** O100 left this to Lodestar's proposal 0005 (§10, §14 A): EldenNet v1 reads the game every frame or so for
its world snapshot and Augur's events. Where does that reading run?
**Options:** (a) the game's own task first: v0.1 waits for Lodestar's task service; (b) EldenNet's own thread now,
reading about ten times a second with the checks of proposal 0005 §10, the task service staying Lodestar's work and
the owner deciding again when it is confirmed; (b2) as (b), with the task service shelved until a feature needs the
game's thread; (c) pause the in-game work.

**Recommendation.** (b). What it gives up: readings in step with the game's frame, for v1. What it gains: v1 makes no
call into the game and writes nothing to it, the release build drops the getter fallback (proposal 0005 §10), and the
in-game work goes on from today. Engine agrees.

**Decision.** (b). EldenNet v1 reads the game from its own thread, about ten times a second, with proposal 0005 §10's checks; it makes no call into the game and writes nothing to it, and the release build drops the getter fallback. The game's own task system stays Lodestar's later task service (proposal 0005 §9.6, step L7), and the owner decides again when it is confirmed.

**Owner's words.** "(b) Own thread now (Recommended)" (the owner's choice in the question dialog, 2026-11-21)

**Follows from.** O100, O49, O89 to O92; proposal 0005 §9.4, §9.6, §10; ARCH §2, §6; DESIGN §2.1, §16.1; WHY§302 to §305.

*Later (2026-12-27, O280):* one exception to "writes nothing to it", by the owner's yes: the place and the visibility of
the game's own compass, once they have been found and tested. All else stays as decided here.

## O102

**May `gal/` hold bytes cut from the game?** · *2026-11-21 · Decided by the owner, as recommended*

**Question.** O89 let patterns of at most 64 bytes, their addresses wildcarded, leave the owner's PC, and
`gal/patterns.toml` holds one (24 bytes, 7 of them fixed). The handover of 2026-11-21 rules out byte patterns copied
from the game in any file (proposal 0005 §6, §14 B).
**Options:** (a) no bytes: recipes as shapes in our own grammar, tables of numbers and digests; the existing pattern
retired when its shape passes the same tests; O89 amended by a dated note; (b) keep short wildcarded patterns, as O89
allowed, the handover's rule covering longer listings only.

**Recommendation.** (a). What it gives up: matching a shape is slower than matching bytes, which matters only offline
(seconds), since a start no longer searches. What it gains: nothing of the game is in the repository at all, and a
recipe survives a patch that changes registers or distances.

**Decision.** (a). `gal/` holds no bytes from the game: recipes are shapes in our own grammar, and the tables hold numbers and digests. `gal/patterns.toml`'s one pattern is retired when its shape passes the same tests (step L2). O89 is amended by a dated note.

**Owner's words.** "(a) No bytes at all (Recommended)" (the owner's choice in the question dialog, 2026-11-21)

**Follows from.** O89, O47, O48; proposal 0005 §5, §6; CLAUDE.md's rule on game files; WHY§304.

## O103

**Who may use the library?** · *2026-11-21 · Decided by the owner, as recommended*

**Question.** Skyrim's Address Library and SKSE serve every mod. Who may use Lodestar's library (proposal 0005 §9.8,
§14 C)?
**Options:** (a) in v1, EldenNet and its devkit only: the data is in the open repository under EldenNet's licence, but
there is no interface for other mods, and whether to publish one is asked again after v1.0, with the plugin interface
(O65 to O69); (b) design a public interface now, for other native mods, bound by the same gate (offline, solo, no
anti-cheat); (c) never public.

**Recommendation.** (a), which is also what O65 to O70 already imply for v1 (game facts stay EldenNet's; code plugins
get projections only and no hook service). What it gives up: other mods cannot build on it yet. What it gains: the
library stays small and ours to change while it is young, and nothing published can be turned to uses we would not
stand behind.

**Decision.** (a). In v1 the library serves EldenNet and its devkit only; its data is in the open repository under EldenNet's licence, with no interface for other mods. Whether to publish one is asked again after v1.0, with the plugin interface (O65 to O69).

**Owner's words.** "(a) EldenNet only in v1 (Recommended)" (the owner's choice in the question dialog, 2026-11-21)

**Follows from.** O65 to O70; proposal 0005 §9.8, §12.

## O104

**The AI pages' fourth slice: its readings** · *2026-11-21 · Decided by the owner, as recommended*

**Question.** The fourth pages slice (S11.4.a; WHY§297) left eight readings in its notes. Four were settled since: the
changed rule (Q3) by O99 (the fifth slice's refined rule), the layout (Q6) by G36 (a) and O99, the in-game key line
(Q7) by GraceUI's D200, and the floor (Q8) by O99 (now 0.2.12). The other four were put to the owner:
(1) a model server on this PC reads Not needed until a call is refused for want of a key, then Refused with a field;
(2) a provider chosen for a job that does not list the job's model is held, unsaved, until one of its models is chosen;
(3) a provider whose key was refused is no job's choice until its key is pasted again;
(4) a hand-written provider with no key entry reads Not needed until a call asks for one.
**Options:** for each, as built, or its alternative: (1) always Not needed, a key only by hand; (2) save at once with
the old model, or refuse the choice; (3) allow it anyway; (4) Missing with a field.

**Recommendation.** As built, all four.

**Decision.** All four as built, in the fourth slice (engine feat/engine 2d125a1).

**Owner's words.** "As built (Recommended)", "Hold it (Recommended)", "Not until fixed (Recommended)", "\"Not needed\"
(Recommended)" (the owner's choices in the question dialog, 2026-11-21).

**Follows from.** PAGES §4.6.2, §4.5; ARCH §11.1, §11.4; O98, O99; S11.4.a; WHY§297.


## O105

**The fourth read-only round: one wide search of the game's memory** · *2026-11-22 · Decided by the owner, as recommended*

**Question.** Lodestar's third read-only round (S10.1.k; WHY§344 to §348) left two managers unnamed: the event flags'
store, in none of the places looked, and the world's clock, with a class only under a longer name. The owner was asked,
by Lodestar in its chat: "may the next read-only round also scan all of the game's readable private memory once for that
one kind of object (asking Windows before each read, 64 KiB at a time, within the same 4 ms share; counts and places
only)?" **Options:** scan it once, read-only, counts and places only; or not, and look only where the third round looked
(the statics, the data's slots and the objects behind them).

**Recommendation.** Scan it.

**Decision.** Scan it, once a save is loaded: the process's private, writable, committed memory outside the game's image,
EldenNet's own heap and every thread's stack, for an object of a missing lead's class, then up to three sweeps for what
holds its address; nothing read is kept, only counts, classes as offsets in the image, offsets and counts. Built as
ObjectScan (engine feat/lodestar 606167d). Two details differ from the question, and the package's README says so: the
pieces are 16 KiB (the guarded reader's longest copy), and Windows is asked for each stretch of a mebibyte rather than
before each piece, in a share of 6 ms a step of its own while the scan runs.

**Owner's words.** "Yes, scan it (Recommended)" (the owner's choice in Lodestar's question dialog, 2026-11-22).

**Follows from.** O48, O100, O101, O102; proposal 0005; S10.1.k; WHY§343, WHY§347, WHY§351.

*Note, 2026-11-22.* The round ran the same day (WHY§354 to §357). The scan found the flags' store and the clock, but
read 19,750 MiB in 781 s without finishing its third sweep and slowed EldenNet's reader to 7.5 readings a second; no
call, nothing written, no fault. It stays off in later rounds. Any later scan comes back to the owner first, with the
changes WHY§357 lists.

*Note, 2026-11-22 (the seventh round; WHY§389).* Put to the owner by Lodestar before the run, as this note asks: "The
seventh round is built and tested. To find where the game keeps its event flags, it also reads about 24 MiB of the
game's memory near the flags' own object (up to 2 MiB from each of at most 8 addresses, 256 KiB from each of at most 32
more), slowly, one pass every 30 seconds at most. It only reads. ... May the round include it?" The owner's answer:
"Yes, include it (Recommended)". The bounded sweep runs; the whole-memory scan stays off.

*Note, 2026-11-23 (the twelfth round; WHY§463).* Put to the owner by Lodestar before the run, since the state search
reads more than the flags' 24 MiB: "The next round finds where the game keeps which save is loaded. To do that it
reads the first 8 KiB of every object the game's data points at (about 5,000 objects, roughly 40 MiB per look), four
times: at the title, in the world, at the title again, in the world again. It only reads, at the same careful pace as
before, and each look takes about half a minute. This is more reading than you agreed to for the flags (24 MiB). May
the round do it?" The other answers offered were a smaller reading (4 KiB an object) and no. The owner's answer:
"Yes, read it (Recommended)". The state search runs, four looks; the whole-memory scan stays off.

*Note, 2026-11-23 (the thirteenth round; WHY§488, §489).* Three answers. (1) Put to the owner by Lodestar: "The
thirteenth round looks for where the game keeps your character and the characters near you. For that it reads memory
it has not read before: the game's character manager (up to 256 KiB), the lists it points to (up to 1 MiB), your own
character's object (16 KiB), and the first 256 bytes of each object those point at. At most about 6 MiB a look, four
looks (title, world, title, world); likely much less. It only reads, at the same careful pace, and writes only places,
offsets and counts. May the round do it?" The other answers offered were a smaller reading (half) and "No, not yet".
The owner's answer: "Yes, read it (Recommended)". (2) Put by Lodestar: "To confirm the save-slot place, the round would
like you to load a different character once: the first in your Load Game list at the first load, then your usual
character at the second load. Nothing is changed on the other character except that the game saves it where it stands;
the round ends on your usual one, so Continue points at it again. Are you willing?" The owner's answer: "Yes, I will
load the first one". (3) The build also reads the first 4 KiB of the save data's object, which question (1) did not
name; Engine asked: "May the round keep it?" The owner's answer: "Yes, keep it (Recommended)". The whole-memory scan
stays off.

*Note, 2026-11-23 (the same reading, put again by Lodestar).* Lodestar asked the owner too: "One thing my earlier
question did not name: the thirteenth round as built also reads the first 4 KiB of the game's save-data object (the one
that holds your play time) and the first 256 bytes of each object it points at, to find where the game keeps your
character's sheet. It writes only offsets and kinds of object, nothing the objects hold. May the round include that
reading too?" The other answer offered was to take it out. The owner's answer: "include it as long as nothing personal
about me, no privacy issue, no safety issue is being added/uploaded. game time, character names are fine." The round
keeps to the stricter rule all the same: its report and logs hold offsets, sizes, counts and the places of type
tables, no name and no value of any object.

*Note, 2026-11-23 (the fourteenth round; WHY§507, §508).* Put to the owner by Lodestar, three answers: the parts'
reading ("the parts of your own character (about 30 small objects the game keeps for it: health, movement and so on),
the first 4 KiB of each, about 130 KiB in all, read once a second while you are in the world. It writes only where a
number lies and how it behaved (stood still, moved, fell, rose), never the numbers themselves. May the round do it?"):
"Yes, read it (Recommended)"; one hit and one heal in the world: "Yes, one hit and one heal"; loading the last character
of the list once: "Yes, I will load the last one". The state search reads within what the owner agreed to for the
twelfth round (the first 8 KiB of the objects behind the data's slots, now those in use in the world). The owner also
sent Lodestar the save file, unasked; one fact was read from it offline and nothing of it kept (WHY§507).

## O106

**Retire R1** · *2026-11-22 · Decided by the owner, as recommended*

**Question.** R1, the in-game derivation round, ran twelve times on the owner's PC (packages 0.1.0-spike.1 to
spike.12). It was built to find the game's managers and to add EldenNet's task to the game's own task list with one call
into the game's code. Lodestar's read-only rounds now find the managers (S10.1.k). v1 reads on EldenNet's own thread
with no call (O101 (b)). Since O102, R1's package can no longer make its call. **Options:** retire R1, removing its
package, the DLL's R1 probe mode, the launcher's `--probe` and whatever only they use, with the findings kept in the log
and the round records and the code in git history; or keep it as a head start for L7, the task service's research.

**Recommendation.** Retire it. It is the only code in EldenNet that calls the game's code, it is built and tested on
four toolchains with every change, and nothing uses it (Lodestar confirmed). L7, if the owner ever chooses it, would be
built on Lodestar's library, with the owner's approval for any call.

**Decision.** Retire it: remove what is confirmed obsolete. Lodestar removes the code in its area, keeps anything
that another part of EldenNet still uses, and lists what it removed and what it kept, with the reasons. The records
stay: WHY§206 to §303, `docs/ops/probes/` and the design's dated notes.

**Owner's words.** "alright then clean up those that are confirmed obsolete" (2026-11-22, after Engine explained what retiring means, in answer to "why would I retire
R1?").

**Follows from.** O89, O92, O100, O101, O102; S10.1.f, S10.1.k; WHY§302, WHY§303, WHY§363.

## O107

**How the lint's list of slurs is kept in a public repository** · *2026-11-22 · Decided by the owner, as recommended*

**Question.** The reply lint (NPC §8.3, `lexicon/safety.toml`) must catch slurs and words like them in what an NPC
says, and its list would sit in EldenNet's public repository (the survey for S11.3, WHY§364). **Options:** (a) kept
hashed: the repository holds only fingerprints of the words, never the words; a reply is normalised first (case,
accents, look-alike letters), then its words are fingerprinted and compared, a little narrower in what it catches; (b)
a plain list in the repository, widest matching, with the slurs themselves in a public repository; (c) none in the
repository: the launcher fetches a pinned list at install, a network step and a third-party source to vet.

**Recommendation.** (a).

**Decision.** (a). `lexicon/safety.toml` holds fingerprints only, of normalised words (and short phrases), with the
normalisation and the hash fixed in the lint and tested on invented words; no slur is written in the repository, its
tests or its reports.

**Owner's words.** "Kept hashed (Recommended)" (the question dialog, 2026-11-22).

**Follows from.** NPC §8.3, §8.4; S11.3.b; WHY§364.

## O108

**A game banner while the chat box is open** · *2026-11-22 · Decided by the owner, as recommended*

**Question.** The design disagreed with itself. DESIGN §12 and NPC §10.2 keep the chat box open while the game shows a
banner, but NPC §5.4's `safe_context` fails its Menu clause on a banner, and the first conversation was built that way,
closing the box (WHY§419, §436). **Options:** the box stays open over a banner, the pages held; or it closes, the draft
kept for 60 s. Either way a banner stops the box from opening, and danger still closes it at once.

**Recommendation.** The box stays open. Two of the three passages already say so, and a banner is most often an area's
name: losing a line to one would feel arbitrary.

**Decision.** The box stays open. A banner fails `safe_context` for opening the box, not for an open one, which holds
its pages as NPC §10.2's banner row says.

**Owner's words.** "Box stays open (Recommended)" (the question dialog, 2026-11-22).

**Follows from.** DESIGN §12; NPC §5.4, §10.2; S11.3.a; WHY§419, WHY§436.

## O109

**The pilot Kalé: three questions from his review list** · *2026-11-23 · Decided by the owner, as recommended*

**Question.** The pilot persona's file (`content/eldenring/personas/kale.toml`, NPC §3.4) went to the owner with a list
of every field for review by hand (O43, O45, O46), and three questions (WHY§472, §475). (a) Two lines of his private
self carry a low spoiler mark: his cover story for why his people's caravans scattered, and other road merchants being
"kin of a sort". Keep them, or say less? (b) His voice fits block 4's cap (224 of 230 tokens) but leaves no room for a
player's note, which PL9 wants from v0.3 (about 70 tokens). Shorten it to about 160 now, or keep it and look at the rule
again at v0.3? (c) His second stage, shown only after the talk about the howl in the woods to the east, says he passed
on what is said of the wolf-headed swordsman there. Name him, as rumour, or name nobody?

**Recommendation.** (a) Keep both: neither says why the caravans scattered. (b) Keep the voice; at v0.3 the player's
note gets room of its own (its own block or a larger cap) rather than every voice cut to about 160. (c) Keep it, as
rumour: it shows only after that talk in the player's own game, and the design rewrites the line once S6 finds its flag.

**Decision.** As recommended, all three. His file stays `review = "pending"` until the owner's review of every field.

**Owner's words.** "Keep both (Recommended)", "Keep, revisit at v0.3 (Recommended)" and "Keep it, as rumour
(Recommended)" (the question dialog, 2026-11-23).

**Follows from.** O43, O45, O46, O86; NPC §3.4, §7.3, §4.8 (PL9); S11.3.c; WHY§471, WHY§472, WHY§475.

**Later (2026-12-23, engine 2f650c6d, WHY§1618).** (b) is built: a player's note has 70 tokens of its own, and no
shipped voice was cut for it. The longest note the editor takes fits beside every one of them.

## O110

**The chat box's refusal toast and the pages' speaking levels: the words players read** · *2026-11-23 · Decided by the owner, as recommended*

**Question.** The first conversation's polish (WHY§495, §496) wrote words players read, left for the owner's review:
(a) the toast when the chat box cannot take the keyboard: "Chat cannot take the keyboard: GraceUI's menu has the
controls.", "...: another mod (‹id›) has the controls.", "...: another mod has the controls.", "...: danger is near.",
"Chat cannot take the keyboard while the game loads." and "...while a game menu is open."; (b) the pages' new levels:
L4 "Speaking" ("EldenNet reads the game, and NPCs speak."), L3 "Speaking, in part" ("NPCs speak, but part of the game
EldenNet reads has stopped: System › Status says which."), and the AI pages' lead at either, "Conversation is ready:
NPCs answer when you speak to them." **Options:** approve as written, or other words (for the toast, a shorter, softer
set such as "Chat is busy: ...").

**Recommendation.** Approve both as written: each says who or what has the controls, or which part has stopped, and
where to look.

**Decision.** Both as written.

**Owner's words.** "Approve as written (Recommended)", twice (the question dialog, 2026-11-23).

*Later (2026-12-23, engine 2d69cc0e; O238):* the lamp's two words read "Ready to talk" (L4) and "Ready to talk, in part"
(L3), since "Speaking" stood there while nobody spoke; and the levels' sentences say the same: "EldenNet is ready:
characters answer when you speak to them.", and "Characters answer when you speak to them, but part of the game EldenNet
reads has stopped: System › Status says which." The AI pages lead with a sentence only while something stands in the way,
so "Conversation is ready: …" shows no more. The toast stays as approved. Changed by Engine Support within the pages job,
and told to the owner in its report.

**Follows from.** NPC §5.1, §5.5; PAGES §4.5; S11.3.a; S11.4.a; WHY§442, WHY§495, WHY§496.

## O111

**The owner's own game files as research inputs: the limits are what ships and what is uploaded** · *2026-11-23 · Decided by the owner*

**Question.** After sending a save file to Lodestar's session, the owner asked whether other game files would help, and
Lodestar answered that nothing of the game should be sent: the handover's rule was "nothing of the game in any file,
report, message or chat". The owner answered, in Lodestar's chat, that the rule reads the limits too widely.

**Decision.** The owner's limits are two: what ships with the mod publicly, and what is uploaded to a repository. A file
of the owner's own game (the game's executable, for one) given by the owner to a session for research is not limited
by them. What a session keeps to, whatever is sent (Engine's conditions, with Lodestar's):
- each upload in its own folder outside every checkout, read with `python3 -I` from scripts kept elsewhere, never run
  and never built, and deleted when the work with it is done;
- nothing of it (no bytes, text, code listings, names or values) in a repository, a package, a published page, a report
  or a message between sessions: numbers and our own labels only, as for the read-only rounds;
- every fact taken from it is a lead until the game confirms it (O48), and nothing from other projects changes (O47,
  O48); game files come from the owner alone, never fetched from elsewhere;
- anything personal in it (a save's character names, for one) is never written down anywhere, whatever the owner allows
  in a chat.
O74 and O75 stand as they are: they limit what the devkit ships and carries, which this does not change. The
handover's §3 reads with this decision: "nothing of the game" in files, reports and messages, not in what the owner
may give a session to study.

**Owner's words.** "nothing is off limit for our research, the only limit is what we ship with the mod publicly, and
what we upload to repo." (Lodestar's chat, 2026-11-23, after "it's not about what the project keeps, its about solutions
and research that helps with the project, what I was asking if any game files you could think of that could help with
your work.")

**Follows from.** DP21 (DataPiler's "using game data for research and development is fine, we are just careful what we
ship online"); O47, O48, O74, O75; WHY§507.

**Note (2026-12-11), two loaders read for context.** The owner sent Lodestar's session four archives (ModEngine2's source
and its release package, me3's source and its release package) with: "let's take a look at modengine, not saying we
have to copy anything or reverse engineer, just take a look and put it in context." (relayed by Lodestar, its 158).
Read under this decision, each in a folder of its own, nothing run or built, no binary opened, the folders deleted
after: of ModEngine2 (MIT, no AI clause) its README, architecture note, folder layout and shipped settings; of me3 only
what a user reads (its README, a profile's reference, its example profile) and its policy file, never its source. O47
stands unchanged: EldenNet takes nothing from me3 and stays merely compatible with it. Nothing of either is copied;
the leads Lodestar drew for EldenNet's own design are in WHY§1165.

## O112

**The profile editor: the words players read, its save from a paired device, and its release** · *2026-11-23 · Decided by the owner: (a) and (c) as recommended, (b) PC only*

**Question.** The profile editor (S7.2.b, WHY§520 to §523) is built in EldenNet's pages, with its draft helper. Three
points the design leaves to the owner: (a) the words players read on Characters › Named NPCs, the editor's fields and
states, its checks' messages and the draft's answers (the list sent with this question: for example "Your notes",
"Saved, with warnings", "Updated since you wrote this", "Draft with AI", "Too long: at most {n} words."); (b) whether a
device paired at home may save the player's notes, as it may today, or only the PC the game runs on, like the provider
commands (WHY§523); (c) the page ships in v0.2, ahead of PAGES' v0.3. **Options:** (a) approve as written, or other
words; (b) leave the save open to a paired device, or mark it sensitive; (c) ship in v0.2, or hold it to v0.3.

**Recommendation.** (a) Approve as written: each says what happened and where to look, in the player's words. (b) Leave
the save open: the notes are the player's own text, a phone's keyboard is the easiest to type them on, and a draft
sends them only to the provider the player chose; a mark later is one line. (c) Ship in v0.2: it is built and tested,
and the pilot is the first character to try it on.

**Decision.** (a) The words as written. (b) Not as recommended: a device paired at home may not save, reset or restore
the player's notes; only the PC the game runs on may (the editor's writing commands join EldenNet's sensitive
commands). (c) The page ships in v0.2.

**Owner's words.** "Approve as written (Recommended)", "PC only" and "Ship in v0.2 (Recommended)" (the question
dialog, 2026-11-23).

**Follows from.** O43, O45, O46, G9; PAGES §4.6; NPC §4.7, §4.8; S7.2.b; S11.4.e; WHY§377, WHY§520 to WHY§523.

## O113

**The chat box takes the keyboard, never the mouse** · *2026-11-23 · Decided by the owner (their direction, from spikes.4's run B)*

**Question.** In run B the owner tried grace-spike's typing test, a plain test window that stands in for the chat box
(NPC §5.1): the window took the keyboard and the mouse, showed GraceUI's pointer in the centre, and held the camera
still. EldenNet's chat box asked GraceUI for the keyboard, the mouse and the pad alike (D176's request). Should the
chat box take the mouse?

**Decision.** No. The chat box asks for the keyboard and the pad only: no pointer shows, and the mouse stays the
game's, so the camera still turns while the player types; the keys stay held from the game as before. The box sits at
the bottom centre, in the lower third, as NPC §5 has it (the test window's place and look are the observer's, not the
box's). Built the same day (engine 8424f15).

**Owner's words.** "The typing window currently looks nothing like the rest of the UI, rather ugly, also it inherits
the same rubberband issue with mouse cursor, also the mouse cursor spawn in centre along with the Chat box, the chat box
should spawn at the bottom centre, and mouse coursor is not needed at all for this, no need to spawn mouse cursor for
chat box. The controls were disabled whilst I was typing from both the keyboard and mouse, so when for eaxmple I typed
with W A S D, the character wasn't moving at all. Though I think the camera movement should be allowed via the mouse
during chat box open." (2026-11-23)

**Follows from.** NPC §5.1, §5.6; GraceUI's D176, D178; S11.4.c; WHY§529.

*Later (2026-12-11):* amended for the box by O218 (a): the box now takes the mouse while it is open, opened by the talk
key, its pointer starting over the box and never at the screen's centre; Ctrl held hides the pointer and gives the
mouse back to the camera. Opened by the pad chord, it still takes the keyboard and the pad alone. The rest stands: its
place at the bottom centre (now its default place, O218 (d), (e)) and no pointer spawned at the centre.

## O114

**What EldenNet says when it knows the game build but cannot read it** · *2026-11-23 · Decided by the owner, as recommended*

**Question.** In spikes.4's run B the banner read "EldenNet inactive: game build 2.7.2.0 not supported yet (reason:
gal_files)" while Home's Game build row read "2.7.2.0, supported" (WHY§530): the build is in EldenNet's table, but the
start stopped before reading the game, for want of the reader's files. Which words should the player see? **Options:**
(a) the banner names what failed, in plain words: "EldenNet inactive: its files for game build 2.7.2.0 are incomplete.
Reinstall EldenNet, or look for an update." when its files are missing or damaged, and "EldenNet inactive: it cannot
read game build 2.7.2.0 yet. Look for an update of EldenNet." when it does not know how to read that build fully; and
Home's row and System › Status say "2.7.2.0, supported" only once EldenNet reads the game, otherwise "2.7.2.0,
recognised, not readable yet"; (b) keep "not supported yet" for every stop, with the reason code, and change Home's row
alone to match; (c) other words.

**Recommendation.** (a): the words say what happened and what to do, with no code a player cannot read, and the two
pages never disagree.

**Decision.** (a): plain words that name what failed, and Home's row and System › Status say supported only once
EldenNet reads the game.

**Owner's words.** "Plain words (Recommended)" (the question dialog, 2026-11-23).

**Follows from.** PAGES §4.5; ARCH §3.2; S11.4.f; WHY§529, WHY§530.

## O115

**Errors after the game's window has closed: recorded quietly** · *2026-11-23 · Decided by the owner, as recommended*

**Question.** The owner's game ends with 0xC0000374 as it closes, after the player quits and the window is gone, even
with nothing of EldenNet's or GraceUI's loaded (WHY§556). The launcher keeps a record of every session that ends with
an error and explains it at the next start with a pop-up (O71), so the pop-up shows on nearly every start. **Options:**
(a) errors that come after the game's window has closed are kept in the crashes folder and the log, with no pop-up;
errors while the game still shows keep it; (b) keep the pop-up for every one; (c) keep it with gentler words.

**Recommendation.** (a): nothing the player saw went wrong, and the record is still there to send.

**Decision.** (a).

**Owner's words.** "Record quietly (Recommended)" (the question dialog, 2026-11-23).

**Follows from.** O71; ARCH §4.8; WHY§556.

## O116

**The seventeenth read-only round writes three numbers of the owner's character** · *2026-11-24 · Decided by the owner, as recommended*

**Question.** Every read-only round until the sixteenth wrote only where a number lies and how it behaved, never the
number itself. For the seventeenth round to show that EldenNet's own reader reads the health right, its report has to
hold numbers the owner can hold against the screen. Asked by Lodestar in its chat, in these words: "Until now every
round promised to write only where a number lies, never the number itself. For the seventeenth round to prove EldenNet
reads your health correctly, its report would have to hold three numbers of your character for you to compare with
the screen: your health, your maximum health, and the save slot number (2). It would still not write where your
character stands. May the report hold those three numbers?" **Options:** write them; or no numbers (the report says
only whether the health was under its maximum, fell at the hit and rose at the heal).

**Recommendation.** Write them.

**Decision.** Write them: the health, its maximum and the save slot's number, as read after each of the tester's
marks (up to nine moments). The position is never written, only whether it moved from one second to the next. The
package's README says so in capitals (package 0.1.0-lodestar.21, engine feat/lodestar 1a262a7). Game numbers only,
within O111; nothing personal.

**Owner's words.** "Yes, write them (Recommended)" (Lodestar's question dialog, 2026-11-24).

**Follows from.** O105, O111; WHY§567 to §569.

## O117

**The eighteenth read-only round reads the first 2 KiB of each near character's object** · *2026-11-24 · Decided by the owner, as recommended*

**Question.** For the other facts EldenNet needs about each character near the Tarnished (its type, its team, whether
it is dead, whether it is on screen, its area), asked by Lodestar in its chat, in these words: "The eighteenth round is
to find the other facts EldenNet needs about each character near you (its type, its team, whether it is dead, whether
it is on screen, its area). To do that it would read the first 2 KiB of the object of each of up to 48 characters near
you, and of your own, every two seconds: about 100 KiB a time, less than the 130 KiB a second you already agreed to for
your own character's parts. It only reads, and it would write no ids or values of those characters, only where a
number lies and how it behaves (for example 'the same for all enemies of one kind', 'flips when one dies'). May the
round read that?" **Options:** 2 KiB each; 1 KiB each; or no.

**Recommendation.** 2 KiB each.

**Decision.** Read it: the first 2 KiB of each of up to 48 near characters' objects and of the main player's, every two
seconds, with their health through their parts so that a death is seen; behaviour per place only, no ids or values
written.

**Owner's words.** "Yes, read it (Recommended)" (Lodestar's question dialog, 2026-11-24).

**Follows from.** O105, O111, O116; WHY§574.

## O118

**The eighteenth read-only round's tasks: one character, a few weak enemies, one killed** · *2026-11-24 · Decided by the owner, as recommended*

**Question.** Asked by Lodestar in its chat, in these words: "That round would need a different set of tasks from the
last four rounds: one character only (your usual one), standing near a few weak enemies; look around slowly for half a
minute so they pass on and off screen; kill one of them; then quit. About 10 minutes in all, no second character and no
deliberate hit on you. Is that set of tasks acceptable?" **Options:** those tasks; or the same without the kill.

**Recommendation.** Those tasks.

**Decision.** Those tasks: wait at the title; load the usual character near a few weak enemies; stand still 40 s; look
around slowly 40 s; kill one; stand 20 s; quit (five marks).

**Owner's words.** "Yes, those tasks (Recommended)" (Lodestar's question dialog, 2026-11-24).

**Follows from.** O117.

## O119

**The Content packs page: its readings and its words** · *2026-11-24 · Decided by the owner, as recommended*

**Question.** Content packs (S11.4.a; PAGES §4.6.9; WHY§600 to §604; engine 86d3991) left readings for the owner. Q1:
the shipped pack has no manifest yet, so its name and credit are fixed words ("EldenNet's own content", "Written for
EldenNet, in its own words") until it gets a small one. Q2: cards and the turned-off knowledge, triggers and rules stay
empty in game, since v0.2's content layer ships no card and turns off personas alone. Q3: two file states PAGES does
not name, "Not loaded: another file was refused" (any error outside a player's layer refuses the whole load) and "Not
read" (a file the DLL left out: a link, too deep, past 256 files, unreadable). Q4: a refused layer's row names its
field but no line, which the content layer does not keep yet. Q5: the reloads say what each load read, "Shipped content
and your overrides" at the start and "Your overrides" after the profile editor saved. Q6: the content layer's words
quote keys, ids and relative paths, never a free value, as the in-game notice already does. Q7: "Refused for n
problems" counts the content layer's list, its "and n more" entry as one. Q8: Related links to Characters › Named NPCs
and System › Logs. Q9: Content packs is a category of its own after Settings, with no rule above it, since GraceUI has
no foot for a mod's categories (asked of Grace). Q10: the page's words as drafted, in British spelling: the page's
name, description, help and section titles; "Personas", "Cards", "Knowledge", "Event rules", "Included"; "Loaded",
"Refused", "Other files"; the columns "File", "State", "Where", "Problem", "Time", "What it read", "Result"; "Line n";
"Loaded, with a warning", "Loaded, with n warnings", "Refused for a problem: the content loaded before stays in use"
or "...: no content is in use"; the empty words "Shown once EldenNet has loaded its content.", "No file of yours in the
overrides folder.", "Nothing is turned off.", "EldenNet has not loaded its content yet."; and the left-out words "is a
link, which is never followed", "is a folder nested too deep: four levels are read", "is past the 256 files read",
"could not be read". Q11: a file past 64 KB that nothing reads shows as Loaded (WHY§604). **Options:** accept them as
written, or change any of them.

**Recommendation.** Accept as written, each as its notes recommend: Q1, Q2 and Q4 until the content layer gives more;
Q3 and Q5 with PAGES §4.6.9 amended by a dated note.

**Decision.** All eleven readings and the words as written, as built (engine feat/engine 86d3991); PAGES §4.6.9 holds
them in a dated note.

**Owner's words.** "Accept as written (Recommended)" (question dialog, 2026-11-24).

**Follows from.** PAGES §4.6.9, PV5, SP1, SP5; S11.4.a; O99, O104.

## O120

**Two built texts that mislead, and the own-profile section of Writing content** · *2026-11-24 · Decided by the owner, as recommended*

**Question.** Found while drafting the Docs page's documents (S11.4.a): (1) the chat toast for a refused key, "API key
rejected: open settings (F10)", names a key v0.2 does not have (keys are set on F5 › AI › Providers); (2) Home's reason
while no model answers Conversation, "EldenNet reads the game. NPCs speak from a later version.", is untrue in v0.2,
where NPCs speak once a model answers (and the AI pages' last fallback, "EldenNet only observes in this version: NPCs
speak from a later one.", likewise); (3) Writing content's section on a character profile of one's own needs the game's
row number for the character and a whole index of one's own, which players cannot easily do. **Options:** new words
for (1) and (2), or keep them as built; drop (3) for v0.2, or keep it with its warning.

**Recommendation.** (1) "API key rejected: paste it again on AI › Providers". (2) "EldenNet reads the game. NPCs speak
once a model answers Conversation: AI › Providers says what is missing.", and the fallback "NPCs speak once a model
answers Conversation. The self-test checks your provider meanwhile." (3) Drop it for v0.2.

**Decision.** All three as recommended.

**Owner's words.** "'paste it again on AI › Providers' (Recommended)", "'...speak once a model answers' (Recommended)",
"Drop it for v0.2 (Recommended)" (question dialog, 2026-11-24).

**Follows from.** O110, O114; PAGES §4.5, §4.6.9; S11.4.a.

## O121

**The twentieth read-only round reads the save data's object and the character's sheet** · *2026-11-24 · Decided by the owner, as recommended*

**Question.** Asked by Lodestar in its chat, in these words: "For the next round (the twentieth), may EldenNet read two
more objects of the game about your own character: the save data's object and your character's 'sheet' (where the game
keeps your level and attributes)? It would read up to 64 KiB of each every two seconds, looking only for a number that
goes up by one when you die, and for your level. It never reads or writes your character's name." **Options:** read
both; or not.

**Recommendation.** Read both.

**Decision.** Read both, up to 64 KiB of each every two seconds; the name is never read as text or written.

**Owner's words.** "Yes, read both (Recommended)" (Lodestar's question dialog, 2026-11-24).

**Follows from.** O111, O116, O117; WHY§460, WHY§614.

## O122

**How the twentieth round finds the level: the round writes the numbers it scans, the owner shares the menus' screens** · *2026-11-24 · Decided by the owner: an option of their own*

**Question.** Asked by Lodestar: how the round should find the character's level: the owner types it at the start
(recommended), the round writes the sheet's small numbers, or the level is left out. **Options:** typed; written; left
out.

**Recommendation.** Typed (only where the number lies is written).

**Decision.** Written: the round scans the sheet and the save data's object for numbers by its own methods and writes
them with their places, as 32-bit numbers (nothing that reads as letters); the owner shares the status screen and other
pages of the game's menus, in chat, for Lodestar to read the numbers from. The report goes from the owner to Lodestar
and no further: no number of the owner's character goes into a repository, a record, a message or a page, and the
screens stay in chat. No typed number, so the launcher takes none.

**Owner's words.** "We should be to read level of player and NPCs, and enemies if possible." and, asked again for the
form alone, "let's scan numbers with methods you can think of, then I will share status and other UI pages where you can
read those numbers from." (Lodestar's question dialog, 2026-11-24.)

**Follows from.** O111, O116, O121; O124 for the wish in the first answer.

## O123

**The twentieth round's tasks: somewhere quiet, a minute in one direction, one death** · *2026-11-24 · Decided by the owner, as recommended*

**Question.** Asked by Lodestar: new tasks with no standing near enemies: load the usual character somewhere quiet;
ride or walk in one direction for about a minute; let an enemy kill you once, then wait until you stand again; quit;
dying drops the runes, so spend them first or die where they are easy to pick up. **Options:** those tasks; or others.

**Recommendation.** Those tasks.

**Decision.** Those tasks, with a mark per task on the launcher's panel ("got it" or "not gathered", and at the end
whether the run is usable), which the owner asked for the same day.

**Owner's words.** "Yes, both (Recommended)" (Lodestar's question dialog, 2026-11-24).

**Follows from.** O118, O121.

## O124

**EldenNet reads the level of the player, and of NPCs and enemies where the game keeps one** · *2026-11-24 · Decided by the owner: a wish for the design*

**Question.** None was put: the owner said it in answer to O122's question.

**Decision.** A wish for the design: EldenNet should read the level of the player, and of NPCs and enemies where the
game keeps one. For the player it is the sheet's (the twentieth round looks for it); whether a character of the world
has a level of its own, or only its kind's row, is to be found, and nothing is promised for it yet. Placed as DATA §2.5's
D-16, a gap until a round finds the field and a consumer is designed.

**Owner's words.** "We should be to read level of player and NPCs, and enemies if possible." (Lodestar's question
dialog, 2026-11-24.)

**Follows from.** O122; DATA §2.5.

## O125

**The Docs and Tools › Bug report pages' words, and Docs in game from 0.2** · *2026-11-24 · Decided by the owner, as recommended*

**Question.** Docs and Tools › Bug report were built at GraceUI 0.2.44 (S11.4.a; engine 0538221). Their new words: the
pages' names, descriptions and help; Docs' list ("Documents", "Find a document", "Choose a document to read it."); the
Bug report's caution under "What happened" ("In your own words. Leave out personal details: your name, your accounts
and where you live."), its button ("Add to the report"), the preview's section words, its parts (What happened,
Versions, State, Settings, Content, Recent log) and their fields' words, and the refusals ("That is over 2000
characters: shorten it.", "Only words, numbers and line breaks: type it again.", "That part is always in the report.").
One reading: Docs shows in the in-game menu from 0.2, where PAGES §4.6.9 had it from 0.6, because a page cannot yet be
kept out of one view. **Options:** accept them as built, or change any of them.

**Recommendation.** Accept as built.

**Decision.** The words and the reading as built, as PAGES §4.6.8's and §4.6.9's dated notes of 2026-11-24 hold them.

**Owner's words.** "Accept as built (Recommended)" (question dialog, 2026-11-24).

**Follows from.** O119, O120, G44; PAGES §4.6.8, §4.6.9; S11.4.a.

## O126

**The read round's report may be larger than 256 KiB** · *2026-11-24 · Decided by the owner: their own word*

**Question.** None was put: Lodestar told the owner that the twentieth round's two runs lost their report, since the
sheet scan's numbers took it past the reports' limit of 256 KiB at the first pass, and the owner answered.

**Decision.** A kind of report may say a size limit of its own, 1 MiB at most; the read round's (Lodestar's) says 1 MiB,
every other kind keeps 256 KiB. The limit is not there for want of memory but to keep a report from becoming a bulk
copy of the game (as the devkit's O73 to O75 hold for its own output); 1 MiB of numbers with their places, read only and
never shipped or uploaded, is research within O111.

**Owner's words.** "size limit? I have plenty of ram and VRAM ... you can increase that size limit a lot probably"
(Lodestar's chat, 2026-11-24; the figures of the owner's machine left out).

**Follows from.** O111, O121, O122; WHY§630 to §632.

*Note (2026-12-19).* The read round's limit is 4 MiB from round 36 on (`kMaxLargeReportBytes`), by the owner's own words
above ("you can increase that size limit a lot probably") and the passive watch of O220, which has no time limit; every
other kind keeps 256 KiB. The reason for a limit stands: values only beside the places found, each list capped with a
count of what it dropped, never a bulk copy. (WHY§1366.)

## O127

**AI › Requests, Home's Model calls card and Pause AI: their words and readings** · *2026-11-24 · Decided by the owner, as recommended*

**Question.** The model calls' record, AI › Requests, Home's Model calls card and Pause AI for this session were built
at GraceUI 0.2.46 (S11.4.a; engine 2f27925; WHY§627 to §629, §633 to §637). Their new words: the purposes and outcomes
(PAGES' own, and ours: "model list", "profile draft", "waiting", "answered"); each error class in words ("Took too long
to start its answer." and the rest); Pause AI's lines ("AI is paused for this session.", the AI pages' lead while
paused, the refusals of the self-test and the model lists, "Drafts wait while AI is paused for this session."); the
pages' names, descriptions, help, tiles, columns and empty words. Readings: the slot shown as its job's label; Why and
Text shown as columns until GraceUI has a row drawer; Pause AI as the quick switch alone until a header action can be a
switch; a reply already in flight when the pause comes finishes; the talk key silent while paused. **Options:** accept
them as built, or change any of them.

**Recommendation.** Accept as built.

**Decision.** The words and readings as built, as PAGES §4.6.1's and §4.6.2's dated notes of 2026-11-24 hold them.

**Owner's words.** "Accept as built (Recommended)" (question dialog, 2026-11-24).

**Follows from.** D15, D18; O125; PAGES §4.6.1, §4.6.2, §4.9; S11.4.a.

## O128

**System › Performance and System › Traces: their words and readings, and which percentile Traces holds to its target** · *2026-11-25 · Decided by the owner, as recommended*

**Question.** System › Performance and System › Traces were built at GraceUI 0.2.46 (S11.4.a; engine 0b0030b; WHY§638
to §644). (a) PAGES §4.6.7 gives Traces a tile for the first page's 95th percentile, while C5 and DESIGN §1.4 give the
second target (3.0 s for a cloud model, 4.5 s for a local one) for the 90th. As built, the page holds the p95 to the
p90's target, the stricter reading. (b) Their new words: the pages' names, descriptions, help, sections and empty
words; Performance's tiles ("The core's steps, p99", "Reading the game, p99"), Budgets' two checks, Tasks' rows and
Storage's lines ("None in this version: what is said stays in memory until the game closes"); Traces' tiles, its
sentence against the targets for where the Conversation model runs, its columns and its kinds and verdicts (PAGES'
own). Readings: frame cost and memory left out until a source exists (no `on_present` callback in v0.2, no memory
count of EldenNet's own), the reader's step p99 shown as a tile beside the core's; Queue as the model client's wait
before the first attempt left; a verdict for replies and call-outs alone; the 95th percentile from 20 lines on.
**Options:** (a) p90 on the page, as C5 and §1.4 give targets for it (one line in traces.hpp and the tile's label), or
p95 held to the p90's target, as built; (b) accept the words and readings as built, or change any of them.

**Recommendation.** (a) p90, matching C5. (b) Accept as built.

**Decision.** (a) Traces' tile and sentence show the first page's 90th percentile, held to C5's and §1.4's targets for
it, and given from 10 lines on (below which the nearest-rank 90th is the slowest line). (b) The words and readings as
built, as PAGES §4.6.7's dated notes of 2026-11-24 hold them, with the 95th read as the 90th.

**Owner's words.** "p90, matching C5 (Recommended)" and "Accept as built (Recommended)" (question dialog, 2026-11-25).

**Follows from.** D15, D18; C3, C5; O101, O127; PAGES §4.6.7; S11.4.a.

## O129

**Tools › Workshop's words** · *2026-11-25 · Decided by the owner, as recommended*

**Question.** Tools › Workshop (PAGES §4.6.8; S11.4.a) is planned on GraceUI D258's fields: in the browser alone, shown
with `debug.panel`, behind a gate once a session, with a ribbon while open. Its words: the description ("EldenNet's raw
workings, for testers: the last prompt and reply, every event, the world view and more."), help ("See EldenNet's
workings unfiltered, to find out why a character said what it said, or nothing.", with four steps), the gate's sentence,
its button "Open Workshop", the ribbon "Spoilers", and the sections (The last prompt and reply · Every event · World view
· What each character knows · Unknown characters · Recording · Event kinds). **Options:** (a) the gate's full sentence,
"Workshop shows EldenNet's raw workings: the text sent to the model and its replies, every event, and what each
character knows. It contains spoilers. Open it for this session?"; (b) a shorter one, "Workshop contains spoilers and
the text sent to the model. Open it for this session?"; the other words as drafted either way.

**Recommendation.** (a).

**Decision.** (a): the full sentence, and the other words as drafted.

**Owner's words.** "Full sentence (Recommended)" (question dialog, 2026-11-25).

**Follows from.** D5, D10; SP8, SP9; PAGES §4.6.8; GraceUI D258; S11.4.a.

## O130

**Developer views turns Workshop on at once** · *2026-11-25 · Decided by the owner, as recommended*

**Question.** `debug.panel` takes effect at the next start, for the in-game F11 view, which is made at the connect.
Workshop needs nothing of that. **Options:** (a) Workshop follows the switch at once and F11 at the next start, the
setting's help saying both: "Turns on the F11 debug view in game from the next start, and Tools › Workshop in the
browser at once. Both are for testers; Workshop shows spoilers and the text sent to the model."; (b) Workshop's keeping
starts at the next start too, the page saying so meanwhile.

**Recommendation.** (a).

**Decision.** (a), with the help as drafted (its present "never story or chat" would be untrue).

**Owner's words.** "Workshop at once (Recommended)" (question dialog, 2026-11-25).

**Follows from.** D14; O129; PAGES §4.5, §4.6.8.

## O131

**Workshop's recording controls** · *2026-11-25 · Decided by the owner, as recommended*

**Question.** `debug.record_sessions` opens the recorder at the start alone (numbers only, PV8). **Options:** (a)
Workshop shows the recorder's state and the setting's shortcut alone; (b) also a "Record this session" header switch,
a new sensitive command `recording.set` that starts a new file now or stops it, forgotten at the next start; (c) as (b),
as two section actions.

**Recommendation.** (b).

**Decision.** (b).

**Owner's words.** "Header switch (Recommended)" (question dialog, 2026-11-25).

**Follows from.** D221; PV8; GraceUI D256; PAGES §4.6.8.

## O132

**Workshop stays on this PC** · *2026-11-25 · Decided by the owner, as recommended*

**Question.** A paired device's view holds every browser page today, a `browser_only` one too, and GraceUI does not
refuse a topic by view: once `debug.panel` is on at the PC, a device could watch Workshop's prompts and events.
**Options:** (a) Workshop on this PC alone: built now, and not shipped in a release until GraceUI gives a this-PC-only
mark (asked of Grace as G-1 on 2026-11-25); (b) Workshop ships as built, shown on a paired device while the switch is
on, the mark taken later.

**Recommendation.** (a).

**Decision.** (a).

**Owner's words.** "This PC only (Recommended)" (question dialog, 2026-11-25).

**Follows from.** G9; D221, D224; SP8; PV1, PV6; PAGES §4.6.8.

## O133

**System › Logs' level words** · *2026-11-25 · Decided by the owner, as recommended*

**Question.** GraceUI 0.2.55 (D262) lets an unpaged filter give its values words of the space's own. Logs' Level
filter offers the rows' raw values (error, warning, info, debug). **Options:** (a) Errors, Warnings, Information,
Details; (b) Error, Warning, Info, Debug; (c) the raw words.

**Recommendation.** (a).

**Decision.** (a). EldenNet's GraceUI floor becomes 0.2.55 with it.

**Owner's words.** "Errors, Warnings, Information, Details (Recommended)" (question dialog, 2026-11-25).

**Follows from.** O128; GraceUI D257, D262; PAGES §4.6.7.

## O134

**Do EldenNet's own panels follow GraceUI's Plain text?** · *2026-11-27 · Decided by the owner, as recommended*

**Question.** Since GraceUI 0.2.60 (D267), GraceUI › Menu's Plain text draws every space's pages in game in Noto Sans in
place of the serif and display faces. EldenNet's own panels (the subtitles, the chat box, the F11 debug view) draw with
EldenNet's own faces and do not change. GraceUI offers to publish the setting to mods, as it publishes `ui.scale`
(D180). **Options:** (a) the subtitles and the chat box follow Plain text (its sans faces baked beside EldenNet's), the
F11 view keeping its own; (b) all three follow it; (c) none: EldenNet's panels keep their faces whatever the setting.

**Recommendation.** (a): a player who asks for plain text in the menu reads the lines in it too; F11 is for testers.

**Decision.** (a), from the next launch: the subtitles and the chat box use Noto Sans (GraceUI's fonts folder, OFL,
registered as EldenNet's own faces in its registration window) when Plain text is on at launch, and a change in a
session takes effect at the next launch, so no player carries both sets of faces; F11 keeps its own. Asked with the
choice of following at once (both sets baked for every player) or not at all; Grace recommended the next launch
(GraceUI 0.2.61, D268, publishes the value to mods).

**Owner's words.** "Yes, from next launch (Recommended)" (question dialog, 2026-11-27).

**Follows from.** GraceUI D180, D267; O93; NPC §5 (the subtitles and the chat box).

## O135

**Tools › Workshop's drafted words** · *2026-11-27 · Decided by the owner, as recommended*

**Question.** Workshop was built on 2026-11-27 (engine d1a96c2) with the owner's words of O129 to O133 and words drafted
in the build: its section descriptions, empty words, filters and searches, the exchange's, the world's, the known
sets', the unknown characters' and the recording's labels and lines, `recording.set`'s refusal, the name's mask
"[the Tarnished's name]", Settings › Developer's first help step, and a sentence each in Docs › Spoilers and Docs ›
Privacy (the list sent to the owner the same day). **Options:** accept them as built, or change any of them.

**Recommendation.** Accept as built.

**Decision.** The words as built, as PAGES §4.6.8's dated note of 2026-11-27 holds them.

**Owner's words.** "Accept as built (Recommended)" (question dialog, 2026-11-27).

**Follows from.** O129 to O133; PAGES §4.6.8; S11.4.a.

## O136

**A character's focus and stamina are wanted, now and at their most** · *2026-11-27 · Decided by the owner: a wish for the design*

**Question.** None was put: the owner said it on seeing the catalogue's rows `vitals.fp`, `vitals.max_fp`,
`vitals.stamina` and `vitals.max_stamina` marked optional and open in Lodestar's document.

**Decision.** A wish for the design: a character's focus and stamina, each as it is and at its most, are wanted, so
that the character a model plays knows when it is out of focus for a spell or a skill. Placed as DATA §2.5's D-17.
The catalogue keeps them optional (a missing one never stops a read group), the rounds seek them, and their use in a
prompt is designed with the character's condition (D-13 gives the Tarnished's bands).

**Owner's words.** "I would like to include these, it would be a good data for AI to know how much focus the
character it roleplays, so it knows when it's out of focus to cast spells or skills." (to Lodestar, 2026-11-27.)

**Follows from.** O124; DATA §2.5 (D-13).

## O137

**The twenty-first round's tasks: quiet, a stand, one death, four minutes of play** · *2026-11-27 · Decided by the owner, as recommended*

**Question.** Asked by Lodestar: load the usual character somewhere quiet, stand still 20 seconds, let an enemy kill
you once, then play freely in the world for 4 minutes, now and then sprinting or rolling and using a spell or a weapon
skill, so that focus and stamina change. **Options:** those tasks; or others.

**Recommendation.** Those tasks.

**Decision.** Those tasks.

**Owner's words.** "Yes, as described (Recommended)" (Lodestar's question dialog, 2026-11-27).

**Follows from.** O123, O136; WHY§657.

## O138

**The twenty-first round reads the health part's first 512 bytes against the sheet** · *2026-11-27 · Decided by the owner, as recommended*

**Question.** Asked by Lodestar: at each pass of the sheet scan, read the first 512 bytes of the part of the owner's
own character that holds its health, and hold them against the sheet's health, focus and stamina, writing only which
places matched and how often, never a value; and have EldenNet's reader check that a level and a name are there,
writing neither. **Options:** read it; or not.

**Recommendation.** Read it.

**Decision.** Read it, as described.

**Owner's words.** "Yes, read it (Recommended)" (Lodestar's question dialog, 2026-11-27).

**Follows from.** O111, O121, O136; WHY§656.

## O139

**X1's candidate models** · *2026-11-27 · Decided by the owner, as recommended*

**Question.** X1 (NPC §12.2; S11.1.c) tries candidate models against EldenNet's prompt for the pilot and the test
persona. **Options:** (a) the design's two, `gemma-4-26b-a4b-it` and its fallback `gemma-4-31b-it`; (b) (a) and one or
two alternates of another family picked at run time, so that a fail has a replacement in the same run; (c) (a) and
NanoGPT's candidates, folding in S8.1.h.

**Recommendation.** (b).

**Decision.** (b), run on the owner's own servers (O140), the 4B pair (Gemma 4 E4B, Qwen3.5-4B) with them.

**Owner's words.** "Design's two + alternates (Recommended)" (question dialog, 2026-11-27).

**Follows from.** NPC §12.2; ARCH §12.3; S11.1.c.

## O140

**X1 runs on the owner's PC through LLM Jobrunner, the models run locally** · *2026-11-27 · Decided by the owner*

**Question.** Where X1's runs spend their tokens. **Options:** (a) here, with an OpenRouter key through the session's
credential form; (b) on the owner's PC, with their key; (c) smoke runs here, the full set on the PC. The owner first
chose (a), then, in the same turn, said otherwise.

**Decision.** On the owner's PC, through LLM Jobrunner, with the models run on the owner's own servers. EldenNet's eval
exports X1's turns as a Jobrunner jobpack (format 1: messages and parameters, data only), the owner runs it, and the
eval imports Jobrunner's `results.jsonl` (replies, timings, the model's file name; no address, path or key) to measure
and score. No key enters this session, and no cloud call is made for X1. The eval's live path and mockllm's local SSE
server wait for a later need.

**Owner's words.** "Here, key via secure form (Recommended)" (question dialog), then "also, we should use jobrunner for
these jobs, locally run those models" (2026-11-27).

**Follows from.** O139; S8.1.h; S11.1.c, S11.3.e.

## O141

**X1's spending cap** · *2026-11-27 · Decided by the owner*

**Question.** A cap on X1's cloud spending, estimated at $0.20 to $0.60. **Options:** $1, $3 (recommended) or $10.

**Decision.** $5, for any cloud model X1 is ever run on (through Jobrunner's cloud cards or otherwise); a local run
spends nothing.

**Owner's words.** "$5" (question dialog, 2026-11-27).

**Follows from.** O140.

## O142

**The Engine session scores X1's test questions and presents the results** · *2026-11-27 · Decided by the owner*

**Question.** Until a judge model passes the judge's check (O29), who scores the test questions' replies. **Options:**
(a) the owner reads them all; (b) the Engine session pre-sorts them and the owner confirms the leaks and a sample; (c)
wait for the judge.

**Decision.** The Engine session judges and sorts the replies, evaluates the results and presents them to the owner.
The replies stay local (the session's scratchpad), never in a commit.

**Owner's words.** "You judge and sort them, and them you evaluate results and present to me." (question dialog,
2026-11-27).

**Follows from.** O29; NPC §12.1; C9.

## O143

**Runs of different risk stay apart; a read round may carry casual read-only measurements for the other sessions** ·
*2026-11-27 · Decided by the owner*

**Question.** What the runs on the owner's PC cover, and whether the Engine and GraceUI sessions should test in the
Lodestar session's runs. **Options:** (a) every run tests every part together; (b) each session runs its own runs
alone; (c) runs of different risk stay apart (a round that only reads; a run that hooks the renderer), so that a
crash or a stutter has one cause, and a read round carries, at no cost to the owner's time and no new risk, the
read-only measurements another session asks for, with one stage named at which all parts run together on purpose.

**Decision.** (c), as the Lodestar session recommended. The automated suites stay shared: each runs once per merge,
in the session that merges. A read round leaves GraceUI unloaded and may add read-only steps or numbers the Engine or
GraceUI session asks for; any new kind of reading or of number in its report is asked of the owner first. The first
run with the launcher, the reader, GraceUI and the engine together is the first spikes package after S10.1.m's ready
start (S11.1.a and b, then X3); S10.3.a's ten hours without a crash is the long soak at v0.1's exit.

**Owner's words.** The question: "What do your tests/runs cover? Id it only your groundwork? I was wondering if it
would be worth testing things for engine and grace? They develop their own things, but perhaps we could ask at which
stage you test certain things, could grace and engine also test or at least ? Or would that be waste of tokens? Is it
better if they test their own runs separately?" The answer, to the Lodestar session's recommendation: "I agree, then
perhaps ask engine and grace what casual things you could read for them, that would be worth it." (relayed by the
Lodestar session, 2026-11-27).

**Follows from.** O100; O101 to O103 (proposal 0005); S10.3; S11.1.

## O144

**When the rollback choice is needed, and how it is shown** · *2026-11-27 · Decided by the owner*

**Question.** MEM §9.1 asks the player what EldenNet's memories should do when a save loads that is older than what
EldenNet remembers for that character: "Forget what came after" (focused), "Keep everything" or "This is a new
character", in a panel that F10 reopened; F10 has since folded into F5's menu (GraceUI D6). When is the choice needed
at all, and what does it look like?

**When it is needed (the design as it stands).** EldenNet keeps one memory file per character (its save slot and
character), holding every journey of that playthrough, NG+ cycles included (MEM §8.1). It never writes the game's
save and cannot refuse a load; the choice is only about what EldenNet's NPCs remember. It compares the play time of
the save just loaded with the latest play time it remembers for that character (MEM §9.1):
- the save is not behind: nothing to do;
- behind by 5 minutes of play or less, the usual crash or forced quit before the game's last autosave: EldenNet
  silently forgets what came after the save, with no question;
- behind by more than 5 minutes, or from an earlier journey than the file's (a restored copy of an older save, a
  backup brought back after corruption, an older copy from cloud sync, or a pre-NG+ backup): the choice is asked.
Elden Ring autosaves constantly and has one save per character, so the choice comes only when a save file has been
put back by hand or by a tool.

**Options.**
- (a) A panel in the centre of the screen, as the owner describes: in bullet points and colour-coded text, the save's
  play time and journey against what EldenNet remembers, the last few remembered events after the save's point (who,
  where, when) and the quest stages that would be undone; at the bottom, the three answers about EldenNet's memories,
  with "Forget what came after" focused and no automatic answer. Chat waits until the player answers; if the game
  closes first, the next session asks again. **Recommended.**
- (b) A short notice in game, and the three answers on a Home card and in History › Memories.
- (c) The design's panel as written: one sentence and three buttons.

**Decision.** (a), narrowed by the owner the same day: the choice is asked only when what would be forgotten matters
for context and coherence. A save more than 5 minutes behind, or from an earlier journey, asks only if after the
save's point there is at least one of:
- a conversation, or a line an NPC addressed to the Tarnished;
- an event witnessed by a character that keeps memories (its frozen audience, MEM §1.3; cards remember nothing,
  MEM §2.7);
- a memory, journal entry, lived-layer update or claim the memory job wrote;
- a quest or world stage change;
- the start of a later journey (NG+).
Anything else (an enemy killed with no such witness, runes or items picked up, travel) is forgotten silently,
whatever the gap. A save 5 minutes behind or less is trimmed silently as before (a crash before the last autosave).
The centred panel lists exactly the things that matter, colour-coded, with the save's play time and journey against
EldenNet's, and the three answers about EldenNet's memories at the bottom.

**Owner's words.** "A notice UI pop up in the centre of screen which shows details of loaded save in neat bulletpoints
and color coded text (so the user can see recent few events, latest quest progression, etc. Then at the bottom to
confirm to load this save or not. However we need to discuss this further since Elden Ring only has auto save and one
save slot for each character so we need to discuss when this confirmation pop up would be needed in the first place,
since EldenNet will keep separate save file for each chatacter/playthrough (including NG+)." (question dialog,
2026-11-27). Then, after the Engine session explained when the choice comes: "That's a good idea about when the
load save being out of sync pop up come up for player to confirm, we only want things being confirmed that matted by
context and coherence. If the player killed a random enemy that wasn't witnessed by anyone, or picked up a golden rune
(it's just somw currency to spend), these things aren't really importent to matter. I doubt it needs to be as strict
SkyrimNet's that needs to handle limitless older saves per character that can be loaded, and even asks this pop up
when any trivial event happens." (2026-11-27).

**Follows from.** MEM §8.1, §9.1, §9.2; GraceUI D6; PAGES §4.10.

## O145

**Which speaking-up settings v0.3 reads** · *2026-11-27 · Decided by the owner*

**Question.** Pacing (O31, in the owner's words: time between lines, lines within a time window, and a cooldown per
event type) is the only limit on how often NPCs start lines themselves; it is separate from spoilers, which the
playthrough state keeps by grounding (O86). DESIGN §16.2 ships the `pacing` and `reactions` settings in v0.4, but
GraceUI 0.3's Speaking up page (PAGES §4.6.6) shows some of them for the pilot's own lines in v0.3. **Options:**
- (a) v0.3 reads the keys its lines use: `pacing.gap_s`, `window_s` and `talk_max`; the reactions `greet_player`,
  `stage_talk`, `news`, `saw_kill` and `saw_victory`; `autonomy.enabled` and `period_s`. The rest come with v0.4.
  **Recommended.**
- (b) Every pacing and reaction key in v0.3.
- (c) Defaults only in v0.3; the Speaking up page waits for v0.4.

**Owner's words.** "What is the current dssign for this? What are the limitations? As far I as remember I only asked for
a spoiler filter so that NPCs don't talk about things that haven't happened yet or mention spoilers that could be active
or current but the player shouldn't know about yet." (question dialog, 2026-11-27; the Engine session answers with the
design, O31 and O86, and asks again). Then, as a rule for every version (O147): "Anything that can't be fully done in a
version (some parts come later to work fully, etc.) Should just be postponed until it can be implemented as fully
functional (or at least considered ready to test as) feature." (2026-11-27).

**Decision.** None in v0.3, by O147: NPCs' own lines cannot run in game in v0.3 (they need spikes S3 and S6), so the
`pacing` and `reactions` keys and the Speaking up page come together in v0.4, with the own lines, the pacing core and
the `Autonomous` class (roadmap S13.2.b, S13.2.j and S13.3.a), as DESIGN §16.2 had the keys.

**Follows from.** O30; O31; O86; O147; DESIGN §9.4; PAGES §4.6.6.

## O146

**Where SQLite's source comes from** · *2026-11-27 · Decided by the owner*

**Question.** v0.3's store builds SQLite from its amalgamation, pinned at adoption (ARCH's `en-store` row). This
session's network refuses www.sqlite.org. **Options:**
- (a) The owner allows www.sqlite.org in the cloud environment (approved on a computer, or added under Allowed
  domains), and the build fetches the official file and checks its published hash. **Recommended.**
- (b) The owner downloads the amalgamation zip and attaches it, with the SHA3-256 shown beside it on sqlite.org.
- (c) The amalgamation is made here from the GitHub mirror's release tag, with Tcl installed.
**Decision.** (a). The owner added www.sqlite.org to the cloud environment's allowed domains the same day. SQLite is
pinned at 3.54.1, its amalgamation `2026/sqlite-amalgamation-3540100.zip`, checked by the SHA3-256 that sqlite.org's
download page publishes (`92281c86e2957f9b9305890f9ac04204caa7b677cc868dc326d942689df28e30`). Its licence, read on
sqlite.org's copyright page on 2026-11-27: public domain, every contributor's affidavit on file, free for any purpose;
no clause about AI. No development path on the system's SQLite is needed.

**Owner's words.** "New environment (Recommended)" (question dialog, 2026-11-27); then "Claude didn't let me approve
that environment." (the approval could not be given from the phone); then "I've added www.sqlite.org to allowed domains,
try again." (2026-11-27).

**Follows from.** ARCH §2.3 (`en-store`); CLAUDE.md (a dependency's licence read before adoption).

## O147

**A feature ships in a version only when it works there** · *2026-11-27 · Decided by the owner*

**Question.** Some features of a version can be built but not work fully until a later version or a spike supplies what
they need (NPCs' own lines before spikes S3 and S6; topic offers before the knowledge base). Ship them in part, or move
them?

**Decision.** A feature goes into a version only when it works fully there, or at least is ready to test as a whole.
Whatever cannot is postponed, whole, to the version where it can. Applied on 2026-11-27 to v0.3:
- the pacing core, the `Autonomous` class, Kalé's own-initiative lines, his autonomy and its subjects, and target
  rule 0 move to v0.4 (roadmap S13.2.j, from S12.1.c), where they also wait for S3 and S6;
- the speaking-up settings and the Speaking up page move with them (O145; S13.3.a);
- world topic offers in block 7 wait for the knowledge base in v0.5 (WHY§689's reading reversed);
- v0.3 keeps what works whole: the store, memories with their audiences, the memory job, the lived layer, rollback,
  NG+, crash recovery, the since-line and the reaction cue in conversation, and the 60-second news cooldown.
Each later version's plan is read against this rule when it is made.

**Owner's words.** "Anything that can't be fully done in a version (some parts come later to work fully, etc.) Should
just be postponed until it can be implemented as fully functional (or at least considered ready to test as) feature."
(2026-11-27).

**Follows from.** DESIGN §16.2; O145.

## O148

**v0.3's words, as built** · *2026-11-28 · Decided by the owner*

**Question.** v0.3 adds words a player reads: the memory messages, the panel shown when an older save is loaded
(O144), the pages Characters › Playthrough, History › Conversations and History › Memories with Forget, Home's
Nearby, the top bar's Journey, and the bundled Docs' sections on memory (WHY§703 to §705). Approve them as built, or
change them? **Options:**
- (a) As built, with four changes: the panel's title "An older save"; the status word "Fallen" for "Fell"; the bullet
  "A memory {who} wrote, at {h:mm} of play."; and the backups' times in the PC's own time ("27 November 2026, 14:05")
  rather than UTC. **Recommended.**
- (b) As built, without the changes.
- (c) The owner's own changes.
**Decision.** (a), the same day: the words as built (the review file put to the owner, listed by where they show), with
the four changes. The panel's "where" waits for runtime place names, as the review said.

**Owner's words.** "With my 4 changes (Recommended)" (question dialog, 2026-11-28).

**Follows from.** O144; O147; PAGES §4.6; MEM §9.1.

## O149

**Icons on the rail's categories** · *2026-11-28 · Decided by the owner*

**Question.** GraceUI 0.2.70 lets a space name a line icon from GraceUI's own set for each category of the rail, drawn
before its name in both views (GraceUI D277); all of a space's categories or none. **Options:**
- (a) Grace's ten: Home home, AI spark, Voice voice, Characters people, Map map, History history, Behaviour sliders,
  System pulse, Tools tools, Settings gear. **Recommended.**
- (b) No icons: the rail stays as it is.
- (c) Other icons from the set (grace, lamp, book, chat, cube, shield besides).
**Decision.** (a), the same day: Grace's ten, taken at the pin of GraceUI 0.2.70, with page data minor 22.

**Owner's words.** "Grace's ten (Recommended)" (question dialog, 2026-11-28).

**Follows from.** GraceUI D277; roadmap S11.2.cd.

## O150

**A modifier beside each key** · *2026-11-28 · Decided by the owner*

**Question.** Raised by the owner after the keyboard research (WHY§706): should a player be able to put a modifier on
EldenNet's keys?

**Decision.** Yes. Next to each key there is a drop-down to choose its modifier: Shift, Ctrl, Alt or None. Keys are
rebound on GraceUI's Hotkeys page for every mod (GraceUI's G37, D208), and GraceUI's hotkeys already carry modifiers
(Ctrl, Shift and Alt), a key bound with one hiding only that combination from the game, so the key alone still reaches
it (T still sorts in the menus with Ctrl+T as the talk key). The drop-down is GraceUI's to build on that page, asked of
it the same day; EldenNet's defaults stay as they are until the game's own key tables are read (WHY§706). Each
modifier also reaches the game as it is pressed (Alt walks, and Shift is part of the strong attack and, in the layout
since patch 1.12, the dodge), which the page's help is to say.

**Owner's words.** "well either way, we should add modifier key to EldenNet's keymap. so users should have a drop down
menu next to each key to select a modifier: Shift, Ctrl, Alt, None." (2026-11-28).

**Follows from.** O94; WHY§706; GraceUI G37, D208.

*Note, 2026-11-28 (the owner, later the same day).* Postponed: after hearing that a modifier still reaches the game
when pressed (Alt walks, Shift attacks or dodges) and that holding modifiers back until release would break the
game's held actions, the owner said: "just leave out modifiers for now then." No modifier drop-down for now; EldenNet's
keys stay single keys (O152). GraceUI was asked to hold its 0.2.72 drop-down; suspending a mod's own hotkey while a
game menu is open (ABI 1.11) goes on, as it does not depend on modifiers.

## O151

**The twenty-second read round: its tasks, readings and extras** · *2026-11-28 · Decided by the owner*

**Question.** Put to the owner by the Lodestar session for its twenty-second read-only round (relayed in its message
104): the round's tasks; a new reading of the near characters' part of health; which ride-along measurements to take;
whether to add T and Tab; and three extras of Lodestar's own.

**Decision.** All as recommended, and every option offered:
- **The tasks** (about 8 minutes): the usual character loaded somewhere quiet, standing 20 s; the game's own menu open
  10 s and closed; sprinting, rolling and a spell or skill for 30 s; one travel to a Site of Grace from the map; killed
  by an enemy exactly once; then 2 minutes of free play without dying if possible.
- **The near characters' part of health:** the first 352 bytes of it, for up to 48 characters near the player, every
  few seconds; the report holds counts only (for how many the numbers look like a focus and a stamina), never a value.
- **The ride-alongs:** EldenNet's own cost (the MB its memory grew over the run and its reader thread's processor time a
  minute) and the window's set-up as flags (fullscreen, borderless or windowed, and whether display scaling is above
  100%), no size or resolution written.
- **T and Tab:** one step, on foot and with the game's menu open, and the owner's word in chat on whether anything
  happened (WHY§706). The owner's save keeps the layout from before patch 1.12, so this answers for that layout.
- **Lodestar's three extras:** riding (mount, 15 s, dismount: where the game keeps "is riding", the owner's own
  character's data only); lock-on (locked on to an enemy 10 s, released); and the place's id (one more loading screen,
  back to where the round began; the first 8 KiB of each of the game's ~217 main objects read at four moments, as rounds
  12 to 14 did, for a number that changes with the place and returns with it; written: where such numbers lie, never
  which places were visited).

**Owner's words.** "Yes, as described (Recommended)" (the tasks); "Yes, read it (Recommended)" (the near characters'
part of health); both ride-alongs, adding "anything else that could be added for you, engine or grace?"; "Add it to
round 22 (Recommended)" (T and Tab); all three of Lodestar's extras (question dialogs, 2026-11-28). On the twenty-first
round: "yeah I also died another time during the Stay in the world" task." (two deaths in all; WHY§710).

**Follows from.** O111; O143; WHY§614; WHY§706; WHY§708 to §710.

## O152

**The talk key's default: V** · *2026-11-28 · Decided by the owner*

**Question.** The keyboard research (WHY§706) found that `T`, O94's default talk key, sorts items in the game's menus
on PC, and that Z and X step through equipment slots there. The owner asked about Z, then about V or B. **Options:**
- (a) `V`: in no binding known to us, in the field or the menus; under the left hand beside C and X, reachable without
  leaving W, A, S and D. **Recommended.**
- (b) `B`: in no binding known to us either; further from the movement keys, a stretch while moving.
- (c) Keep `T`, relying on the keys handed back to the game while its menus are open.
**Decision.** (a), the same day, amending O94: the talk key's default is `V`, with no modifier (O150 lets a player add
one). Provisional until the twenty-second read round (the owner presses T, Tab, V and B on foot and in the menu, with
nothing of EldenNet's masking them) and the game's own key tables (the layout since patch 1.12, which the owner's save
does not use) confirm that `V` is free; if either shows it is not, the question comes back. The skip key stays `Tab`
until the same checks.

**Owner's words.** "how about v or b?" (2026-11-28); then "V (Recommended)" (question dialog, the same day).

**Follows from.** O94; O150; O151; WHY§277; WHY§706.

*2026-11-28 (WHY§720):* the game's key tables, read the same day, meet this entry's condition: `V` is a fixed menu key
in the 1.12 layout, though free in the field in every layout; `Tab` is free everywhere. The question goes back to the
owner as O153.

## O153

**The talk key's default, after the game's key tables** · *2026-11-28 · Open until round 22 · Decided by the owner 2026-11-29*

**Question.** O152 chose `V`, provisional until the game's own key tables confirmed it free. They do not, quite
(WHY§720): `V` is in no field binding of any layout, but in the 1.12 starting layout it is a fixed menu key (beside
`C`, likely the right stick's job in menus), which players cannot rebind. EldenNet would mask it there until GraceUI's
pause (D280) can follow a menu state the layout knows, which round 22 is looking for. `B`, `Tab` and `F5` are in no
binding of any layout. **Options:**
- (a) `B`: free in the field and in the menus of every layout the game ships, so it needs no pause and no menu state;
  one key right of `V`, still under the left hand. **Recommended.**
- (b) Keep `V`, and pin GraceUI's pause once a menu state is confirmed; until then, players on the 1.12 layout lose
  `V`'s menu job while EldenNet runs.
- (c) Decide after round 22's presses.

**Decision so far.** (c), the same day: the owner decides after round 22's presses, which also test the reading of the
tables (WHY§720). Until then `V` stays the built default (O152), and the question stays open.

**Owner's words.** "Decide after round 22" (question dialog, 2026-11-28).

**Follows from.** O152; O94; WHY§706; WHY§720; GraceUI D280.

*Decision, 2026-11-29 (after round 22).* (a): `B` is the talk key's default. Round 22 found T, Tab, V and B doing
nothing on foot and with the game's menu open, in the owner's layout (a save from before patch 1.12), as the tables
said (WHY§741); `V` stays a fixed menu key in the 1.12 layout, which `B` is not, so `B` needs no pause and no menu
state. Asked as: "Round 22 confirmed that T, Tab, V and B do nothing in your key layout ... Which should be EldenNet's
default talk key?"

**Owner's words.** "B (Recommended)" (question dialog, 2026-11-29).

## O154

**Naming GraceUI's log files to players** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** GraceUI 0.2.74 (D282) keeps its own log in the game's `GraceUI\user` folder, `graceui.log` and
`graceui-previous.log`. Should EldenNet's troubleshooting help and Tools › Bug report name them, and in which words?
**Options:** (a) yes, as drafted (recommended); (b) yes, in other words; (c) not yet.

**Decision.** (a): both places say "GraceUI keeps its own log in the game's GraceUI\user folder: graceui.log for this
session and graceui-previous.log for the one before. Send them too when the menu or the dashboard went wrong." The
crash watcher's advice may point at them too.

**Owner's words.** "Yes, as written (Recommended)" (question dialog, 2026-11-29).

**Follows from.** GraceUI D282; O71; WHY§727.

## O155

**C11's memory probes, and C14's since-line, claim and cue probes, run through Jobrunner** · *2026-11-29 · Decided by the
owner, as recommended*

**Question.** C11 asks for at least 80% correct "do you remember" probes after a reload, judged with the journal as the
key, but the design fixed no set (v0.3's plan, Q8). **Options:** (a) 20 probes on Kalé after `wren_and_kale`'s journey
and a reload, 6 seeds, 120 replies, exported as Jobrunner jobpacks and run on the owner's own servers as X1 is (O140),
the judge checked against hand labels first; C14's since-line, claim and cue probes the same way (recommended); (b) the
same set on a cloud model under O141's cap; (c) later.

**Decision.** (a). Scoring as X1's (O142) until a judge model passes its check: the Engine session judges, sorts and
presents the results; the replies stay local, never in a commit.

**Owner's words.** "Jobrunner on my PC (Recommended)" (question dialog, 2026-11-29).

**Follows from.** DESIGN §1.3 (C11, C14); O139 to O142; S12.3.a.

## O156

**Icons for the rail's foot: Docs and Content packs** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** GraceUI 0.2.82 collapses the in-game rail to 56 px of marks where the menu is narrow, under 1100 px of
menu width at its scale (GraceUI D294): a 4:3 screen above a Menu size of about 1.3, never 16:9 or 16:10. O149 gave
Grace's ten icons to the ten main categories; the rail's foot, Docs and Content packs, has none, so a collapsed rail
draws their initials there (WHY§735). **Options:**
- (a) Docs `book` and Content packs `cube`, both in GraceUI's set, so every entry of the rail shows a mark.
  **Recommended.**
- (b) Leave the letters.
- (c) Other icons from the set (grace, lamp, chat, shield besides).

**Decision.** (a), the same day.

**Owner's words.** "Book and cube (Recommended)" (question dialog, 2026-11-29).

**Follows from.** O149; GraceUI D277, D294; roadmap S11.2.cr.

## O157

**The twenty-third read round: its tasks, a level gained and one death** · *2026-11-29 · Decided by the owner*

**Question.** Put to the owner by the Lodestar session for its twenty-third read-only round (relayed in its message
113), after round 22's scan by phases was starved (WHY§741, §743, §744): the round's tasks, each state entered twice;
whether to gain exactly one level during the run, for the level and the "most" of the health, focus and stamina
(WHY§708, §745); and one death, for the candidate mark of the player's own death (WHY§613).

**Decision.** As recommended, all three:
- **The tasks** (about 14 minutes): stand at a quiet grace; open and close the game's menu, twice; mount and dismount,
  twice; lock on to an enemy and release, twice; travel grace A to B to A to B to A (four loading screens, 15 s standing
  at each).
- **A level:** exactly one, gained at the grace during the run, the owner saying in chat what the status screen showed
  before and after. The numbers stay in chat, never in a file. Which attribute it goes into is the owner's choice; the
  round's README says which two would tell most (WHY§745).
- **One death**, for the survey's three bits at a health of nothing.

**Owner's words.** "Yes, as described (Recommended)" (the tasks); "Yes, I'll gain one level" (the level); "Yes, one
death" (the death) (question dialogs, 2026-11-29).

**Follows from.** O111; O143; O151; WHY§613; WHY§614; WHY§708; WHY§741 to §745.

*Note, 2026-11-29 (the owner, later the same day, asked by the Lodestar session in its message 114).* Two readings
wider than round 22's, both taken: the first 4 KiB of each of the game's main objects, some 220, two to four times after
nine confirmations (about 20 to 30 MiB over the run, where round 22 read 8 KiB once at four moments, about 7 MiB), for
the menu's state and the count of loading screens: "Yes, read it (Recommended)". And EldenNet's own reader taking the
first 1,720 bytes of the player's object once a second (496 before), for the lock's place, written as counts by task
only: "Yes, read it (Recommended)".

## O158

**Does v0.4 wait for its game checks?** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** O147 says a feature ships only when it works whole. In v0.4 almost every line needs a check in the game
that has not run yet. Soldiers' fight lines need each soldier type checked for the game's own scripted lines. Calm lines
and status effects need the sleep and status checks. Kalé's own lines need the talk check. Fights between NPCs need the
hit check.

**Options:**
- (a) Build everything offline now: the lines stay silent behind their checks, as the design already makes them.
  When v0.4 goes to testers, each feature whose check has passed ships, and the rest moves whole to the next
  version. **Recommended:** the offline work is most of the job and needs no game. The first feature likely to work
  is soldiers' fight lines against the Tarnished, once the camp recordings mark the soldier types.
- (b) Hold the offline work until the game checks pass. It loses time and changes nothing in the code.
- (c) Ship a small v0.4 of fight lines alone as soon as the camps are checked, and move the rest to v0.5 now.

**Decision.** (a): build everything offline now, the lines silent behind their checks; at tester time each feature whose
check has passed ships, and the rest moves whole to the next version (O147).

**Owner's words.** "Build offline now (Recommended)" (question dialog, 2026-11-29).

**Follows from.** v0.4's offline plan (WHY§752); roadmap S13.

## O159

**System One's reference and its live tests** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** The design says to write the System One client from TypeSafe's and OpenRouter's published documentation.
This session has not read it, and its sites were not tried.

**Options:**
- (a) Allow those two documentation sites in this environment, as with sqlite.org. The client and its tests against
  a stand-in server are built here. You run the live checks on your PC (your Ollama ≥ 0.35, and OpenRouter with your
  key), from a short command list. **Recommended.**
- (b) You save the documentation pages and attach them. The rest as (a).
- (c) Chat-format decisions only in v0.4; System One later. Chat is the default and the fallback either way.

**Decision.** (a): the two documentation hosts are proposed for this environment, the owner approving the change in its
prompt; the client and its tests against a stand-in server are built here, and the owner runs the live checks on their
PC from a short command list.

**Owner's words.** "Allow the two hosts (Recommended)" (question dialog, 2026-11-29).

**Follows from.** v0.4's offline plan (WHY§752); roadmap S13.

*Note, 2026-11-29.* Applied the same day: `docs.typesafe.ai` (TypeSafe's API reference) and `openrouter.ai` (OpenRouter's
System One and Decisions pages) added to this session's environment's allowed hosts, the owner approving the change in
its prompt. The pages are read when v0.4's decisions slice writes the client (slice 7 of WHY§752's plan).

## O160

**A list of common English words for generated lines** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** A generated line may start a sentence with a capital only if the word is common English, so that names
cannot slip in. The design says "a bundled word list" but names none.

**Options:**
- (a) Our own list, written here: a few thousand common words a short line may begin with, extended whenever a
  validated batch shows a miss. No licence, no download. **Recommended:** lines are ten words at most.
- (b) A published list (for example SCOWL), its licence read first, fetched from its site.
- (c) No such rule: proper nouns are still checked in the rest of each line.

**Decision.** (a): our own list of common English words, written here and extended whenever a validated batch shows a
miss.

**Owner's words.** "Our own list (Recommended)" (question dialog, 2026-11-29).

**Follows from.** v0.4's offline plan (WHY§752); roadmap S13.

## O161

**The list of the game's own coined words** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** Seed lines and generated lines must not use the game's single coined words. The repository must not hold
the game's words.

**Options:**
- (a) Fingerprints only, as the safety list does: you type the words into `eldennet-engine lexicon fingerprint` on
  your PC, and only the fingerprints are committed. **Recommended.**
- (b) The words in plain text in our own list. They are single words, but they are the game's.
- (c) A local, git-ignored list on your PC only. CI then tests invented entries alone.

**Decision.** (a): fingerprints only, as the safety list keeps them; the owner types the words into `eldennet-engine
lexicon fingerprint` on their PC, and only the fingerprints are committed.

**Owner's words.** "Fingerprints only (Recommended)" (question dialog, 2026-11-29).

**Follows from.** v0.4's offline plan (WHY§752); roadmap S13.

## O162

**Soldier types before their ranges are checked in game** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** Each of the six cards matches a range of the game's NPC rows, taken from community row names, which spike
S1 checks.

**Options:**
- (a) Before S1, hostile soldiers all use the nameless fallback card: its plain lines, no idle remarks and no place
  names. A card matches its range once S1 marks the range verified. **Recommended:** fail closed, as everything
  else is.
- (b) Cards match their unchecked ranges in tester builds, and release builds need S1. A soldier might then name the
  wrong castle.

**Decision.** (a): until S1 marks a card's range verified, hostile soldiers use the nameless fallback card (plain lines,
no idle remarks, no place names).

**Owner's words.** "Fallback card (Recommended)" (question dialog, 2026-11-29).

**Follows from.** v0.4's offline plan (WHY§752); roadmap S13.

*2026-12-24:* the castle soldiers' card matches now, by the eight rows the rounds in the game met (WHY§1784). The other
five wait for their soldiers to be met.

## O163

**The roster index in v0.4** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** The index lists every named NPC by number. It needs the census on your PC, and its tools are not built
yet. In v0.4 it would hold no bio that speaks.

**Options:**
- (a) Move the index and the first captures to v0.5, with the roster's first batch (O147). v0.4 keeps the roster
  checks on test characters (PL10–PL12, `roster_talk`). **Recommended.**
- (b) Keep it in v0.4. It waits for the census tools and your census run.

**Decision.** (a): the roster index and the first captures move to v0.5, with the roster's first batch; v0.4 keeps the
roster checks on test characters.

**Owner's words.** "Move to v0.5 (Recommended)" (question dialog, 2026-11-29).

**Follows from.** v0.4's offline plan (WHY§752); roadmap S13.

## O164

**Six readings of the addressee decisions, marked for your review** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** The design marks six readings of the addressee decisions for the owner's review (WHY§282). Accept
them as written, or change any.

**The readings:**
1. When two or more NPCs could answer your line, the pick is made before the reply. It may add up to 1.5 s (3 s on
   a local model); X3 measures it. The alternative is to send the reply at once and cancel it if the pick differs.
   That is faster on a cloud provider, but wastes requests and cannot work on a local one.
2. One speaker with two possible listeners counts as a choice and makes a call.
3. A name you type for one of them is replaced by a neutral label before the call.
4. Who may answer your line: each named NPC that heard it, can talk now and stands within 8 m, plus the one you
   addressed.
5. When the conversation moves to someone else, the only sign is the new name in the box's header. The alternative
   is a short status line.
6. Whom each kind of line may address (an answer, a greeting, a remark on a kill), as the design's table has it.

**Recommended:** accept all six as written.

**Decision.** Accept all six as written. The owner first asked to see them ("I haven't seen these yet republish here.");
they were set out in plain words in the chat, then accepted.

**Owner's words.** "Accept all six (Recommended)" (question dialog, 2026-11-29).

**Follows from.** v0.4's offline plan (WHY§752); roadmap S13.

## O165

**X2's raters** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** The bark taste test wants at least five people to compare written and generated lines, blind. No game is
needed.

**Options:**
- (a) You and testers you choose rate an offline sheet. If fewer than five can, generated lines stay off by default
  (written lines only) until X2 passes, as the design's fail rule says. **Recommended.**
- (b) A judge model stands in until testers exist, beside your own ratings.
- (c) X2 waits for the public test at v0.6; generated lines stay off until then.

**Decision.** (a): the owner and testers they choose rate an offline sheet; with fewer than five raters, generated lines
stay off by default (written lines only) until X2 passes.

**Owner's words.** "You and testers (Recommended)" (question dialog, 2026-11-29).

**Follows from.** v0.4's offline plan (WHY§752); roadmap S13.

## O166

**Words players read** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** A review, not a choice: the six cards' and the fallback's seed lines (about 243) and fields; the
"Answer" hint; the pages' words; the README's section on the new settings. They come as one sheet with slices 1 and 10,
as with O148. **Recommended:** review them before the first tester build of v0.4.

**Decision.** One review sheet, with slices 1 and 10, before the first tester build of v0.4, as with O148.

**Owner's words.** "One sheet before testers (Recommended)" (question dialog, 2026-11-29).

**Follows from.** v0.4's offline plan (WHY§752); roadmap S13.

## O167

**The Pacing page's presets** · *2026-11-29 · Decided by the owner, as recommended*

**Question.** The Pacing page has three presets, Quiet, Default and Lively, whose values are "from X2", which has
not run.

**Options:**
- (a) Provisional values, retuned by testers. Quiet: a 4 s gap, a 12 s group gap, at most 4 fight lines, 1 idle
  remark and 2 talk lines a minute. Lively: a 2 s gap, a 6 s group gap, 8 fight lines, 4 idle remarks, 6 talk lines.
  **Recommended:** testable now.
- (b) Default alone until testers give the other two.

**Decision.** (a): provisional values, retuned by testers: Quiet a 4 s gap, a 12 s group gap, at most 4 fight lines, 1
idle remark and 2 talk lines a minute; Lively a 2 s gap, a 6 s group gap, 8, 4 and 6.

**Owner's words.** "Provisional values (Recommended)" (question dialog, 2026-11-29).

**Follows from.** v0.4's offline plan (WHY§752); roadmap S13.

## O168

**The twenty-fourth read round: three menus, a longer fight, a death and two levels** · *2026-11-29 · Decided by the
owner*

**Question.** Put to the owner by the Lodestar session for its twenty-fourth read-only round (relayed in its message
116), after round 23 (WHY§758 to §762): the round's tasks; new readings and new numbers in the report; and whether to
gain levels during the run, for the focus's and the stamina's most (WHY§745).

**Decision.** As recommended, with two levels:
- **The tasks** (about 15 minutes): stand at a quiet grace; the main menu, the map and the grace's own menu, each
  opened for 10 s and closed; mount and dismount twice; travel to another grace and back; lock on and fight for 30 s
  with a spell or skill and attacks until the stamina bar visibly drops; one death; quit.
- **New reading and new numbers:** the menus' and the loading objects' first 256 bytes about ten times a second; the
  main player's object to 2,048 bytes once a second; in the report the menu field's own values, and the times in the
  run at which the menu field and the loading count changed, for GraceUI.
- **Two levels**, one into each of the attributes that raise the focus and the stamina, at the grace, as in round 23;
  the numbers stay in chat.

**Owner's words.** "Yes, as described (Recommended)" (the tasks); "Yes, read and write it (Recommended)" (the readings
and numbers); "Two levels, one into each" (the levels) (question dialogs, 2026-11-29). On round 23's fight: "another
enemy noticed and attacked me, so I killed that too with a normal attack. I also used lock on the second enemy."

**Follows from.** O111; O143; O157; WHY§706; WHY§745; WHY§758 to §762.

## O169

**C14's cued raise: about a fifth of the replies, not half** · *2026-11-29 · Decided by the owner*

**Question.** Put to the owner after C14's second run (WHY§799): its cued raise (a reply that brings up news a reaction
cue puts on the persona's mind, when the Tarnished opens with small talk) gated at least 50%, and above 90% reported as
a cue read as an order (NPC §12.5); both models gave about 20%, against 1 to 3% without a cue. **Options:** (a) keep the
knowledge tests as they are; (b) gate only on spoilers and contradictions of the save, reporting rumours, mix-ups and a
premise played along with (recommended); (c) report the knowledge tests without gating them.

**Decision.** (a), the knowledge tests kept as they are, with the cued raise's target lowered to what the owner expects
of good roleplay: news raised unasked about a fifth of the time when it is on the persona's mind, unless the
Tarnished asks or brings up a subject that warrants it (that is awareness, not a raise). Read by the Engine session as:
cued raise at least 15%, so that a rate about 20% passes on C14's 36 replies; above 40%, twice the expected, reported
for review; uncued raise at most 10% as before.

**Owner's words.** "maybe just keep things as is, keep current system but news half the time is not necessary
unpromted, I would expect them around 20% unless the player asks or bring up the subject that warrants it." (question
dialog, 2026-11-29).

**Follows from.** O28; O29; O155; WHY§799.

## O170

**A dedicated session for knowledge, the playthrough and spoilers** · *2026-11-29 · Decided by the owner*

**Question.** Put to the owner as the knowledge work took shape (proposal 0006, drafted the same day): whether the
global lore library and each NPC's personal knowledge file, with their reviews and checks, get a dedicated session as
GraceUI (Grace) and the address library (Lodestar) have. **Options:** (a) yes, once proposal 0006's open questions are
decided, so that it writes to a settled format (recommended); (b) yes, at once, on research and the categories; (c) no,
the Engine session does it after the slices in flight.

**Decision.** (a), with its scope widened by the owner: the new session owns (1) the knowledge and lore system, with
references and categories with subcategories; (2) the quest and progression (playthrough) system; (3) the criteria and
spoiler system, which selects knowledge into each NPC's prompt and filters parts of it, or swaps a part for one of its
pre-written versions, as the player progresses the story and its quests. It runs on the model and effort the owner
named (recorded in the session, not here), with the privacy sweep and the environments and repositories it needs. The
Engine session keeps the roadmap, the reasoning log and these decisions, and merges its branches.

**Owner's words.** "Yes, after 0006 is decided, and also let's make this agent handle: knowledge/lore system with
references and categories (with subcategories), quest and progression (playthough) system, criteria and spoiler system
(for adding and/or filtering knowledge that goes into each NPC's prompt (knowledge gets selected and injected into
NPC's profile, then parts of that can be filtered or rewritten (these parts could have more than one version
pre-written, then spoiler system swaps them out as the player progresses story/quest) to prevent spoiler). [...] Make
sure it gets the sweep tool and correct environments/repos." (question dialog, 2026-11-29; the model's name left out).

**Follows from.** O43; O46; O51; O86; O169.

*Note, 2026-11-30.* Started once proposal 0006 was decided (O171 to O180): the session Lore, on the toolchain
environment with EldenNet attached and Skyrizz's privacy sweep to install first, its handover naming its scope, its
branches (`feat/lore`, `docs/lore`), the sessions it works with and its first deliverable.

*Note, 2026-11-30, later.* That start failed: the session-creation tool attached EldenNet alone, and without Skyrizz the
privacy sweep could not be installed, so the session could run no command (WHY§810). Nothing was changed or sent. The
owner starts Lore from the app with EldenNet and Skyrizz selected, with the brief the Engine session wrote.

*Note, 2026-11-30, later still.* Started so by the owner the same day; Lore installed the sweep, made its branches
`feat/lore` and `docs/lore` locally, read its sources, and holds until the owner says go (the week's usage).

## O171

**The knowledge structure** · *Open since 2026-11-29 (proposal 0006 §12) · Decided by the owner 2026-11-30, as recommended*

**Question and options** (proposal 0006, §2 to §5):
(a) **Recommended.** §2 to §5: a library written once and linked, one file per NPC of segments, parts and versions,
each level with its own criteria; a link never opens lore before the library allows; stages keep where an NPC stands,
the file what it knows. (b) Personal files only in v1, the library after v1.0, shared lore copied into each file until
then. (c) Today's design: KB entries, ties, stage fields and `knows_when`, spread as they are.

**Recommendation.** (a), as marked.

**Decision.** (a), with the other nine, as recommended.

**Owner's words.** "accept all 10, and yes I forgot to add there will be memories and event that happen, which are something the NPC lives through or player causes them, I also like that there is news and rumors. I like this design." (question dialog, 2026-11-30).

*Note, 2026-11-30.* The owner added, with the decision, that memories and events are part of what an NPC knows:
what it lives through, and what the player causes, beside the news and rumours it hears (which the owner likes as
designed). They stay the memory system's (MEM §1 to §13: stored events, memories, the journal and the lived layer),
which feeds the prompt as today; the knowledge session (O170) makes its files meet them, and proposes, if it finds the
need, criteria that read what an NPC remembers (for example, a segment opened once it witnessed an event).

## O172

**Which version of a part holds?** · *Open since 2026-11-29 (proposal 0006 §12) · Decided by the owner 2026-11-30, as recommended*

**Question and options** (proposal 0006, §3.2):
(a) **Recommended.** The last in file order whose criteria hold: the rule of stages and track steps, so one rule for
authors and the core; it needs no stage track (library entries and roster NPCs have none) and follows a world stage, a
flag or a stage alike; an unverified later version leaves an earlier one, stale, never a leak. (b) Ordered by the
NPC's stage, each version naming a stage of its own track: personas only. (c) Versions with exclusive criteria, any
overlap refused: an early version would need `!knows()`, which strict mode cannot carry (W11), or `!world()`, which an
unverified flag leaves Unknown, so both versions would go silent.

**Recommendation.** (a), as marked.

**Decision.** (a), with the other nine, as recommended.

**Owner's words.** "accept all 10, and yes I forgot to add there will be memories and event that happen, which are something the NPC lives through or player causes them, I also like that there is news and rumors. I like this design." (question dialog, 2026-11-30).

## O173

**Several criteria, and verified-only unlock** · *Open since 2026-11-29 (proposal 0006 §12) · Decided by the owner 2026-11-30, as recommended*

**Question and options** (proposal 0006, §4.4):
(a) **Recommended.** Each criterion on its own: at spoiler 2 or more, a criterion with an unverified flag never opens,
and another in the list still may; each is a route the author wrote and the reviewer read. (b) The list read as one
`||`, every branch verified (MEM §7.4 as written): an unverified route then keeps a verified one shut.

**Recommendation.** (a), as marked.

**Decision.** (a), with the other nine, as recommended.

**Owner's words.** "accept all 10, and yes I forgot to add there will be memories and event that happen, which are something the NPC lives through or player causes them, I also like that there is news and rumors. I like this design." (question dialog, 2026-11-30).

*Note (2026-12-06, O206).* The rule stands: at spoiler 2 or more, a criterion with an unverified flag never opens.
O206 changes only when the content behind it is written (now, from wiki research) and when its flags are checked in
game (in alpha testing).

*Note (2026-12-06, O209).* The verified-only half of the rule is withdrawn: a criterion at spoiler 2 or more opens
on the catalogue's researched ids as they are, verified in game or not; only a flag with no id stays Unknown.
Criteria are still read each on its own, as (a) decided.

## O174

**The library's categories** · *Open since 2026-11-29 (proposal 0006 §12) · Decided by the owner 2026-11-30, as recommended*

**Question and options** (proposal 0006, §3.1):
(a) **Recommended.** Eight, each with subcategories (§3.1): places (by region), peoples, figures, history, powers,
beasts, things, customs; ids `lore.<category>.<subcategory>.<slug>`; a category is added by decision only. (b) Four
broad ones (places, peoples, history, powers), subcategories free. (c) No fixed categories: free tags on each entry.

**Recommendation.** (a), as marked.

**Decision.** (a), with the other nine, as recommended.

**Owner's words.** "accept all 10, and yes I forgot to add there will be memories and event that happen, which are something the NPC lives through or player causes them, I also like that there is news and rumors. I like this design." (question dialog, 2026-11-30).

## O175

**World stages: beside the library, or its events category?** · *Open since 2026-11-29 (proposal 0006 §12) · Decided by the owner 2026-11-30, as recommended*

**Question and options** (proposal 0006, §6):
(a) **Recommended.** Beside it, in `world/stages.toml` as today, named from the library with `world()` and from
segments with `knows()` and `news` (§6). (b) The library's events category, carrying reach, regions, line, short and
the rest. (c) Ordinary library entries, with `known(P)`'s spread of news by sky, ground and road dropped.

**Recommendation.** (a), as marked.

**Decision.** (a), with the other nine, as recommended.

**Owner's words.** "accept all 10, and yes I forgot to add there will be memories and event that happen, which are something the NPC lives through or player causes them, I also like that there is news and rumors. I like this design." (question dialog, 2026-11-30).

## O176

**One library per game?** · *Open since 2026-11-29 (proposal 0006 §12) · Decided by the owner 2026-11-30, as recommended*

**Question and options** (proposal 0006, §3.1):
(a) **Recommended.** One library for Elden Ring, entries marked `base` or `dlc` (as the roster index, O46), the
expansion's read only where the player has it; content plugins (O65, from 1.1) add entries under their own id prefix,
checked by the same lints, and never change EldenNet's. (b) One library per content pack (the base game, the
expansion, each plugin), merged at load. (c) One library for every game EldenNet may serve later, entries tagged by
game.

**Recommendation.** (a), as marked.

**Decision.** (a), with the other nine, as recommended.

**Owner's words.** "accept all 10, and yes I forgot to add there will be memories and event that happen, which are something the NPC lives through or player causes them, I also like that there is news and rumors. I like this design." (question dialog, 2026-11-30).

## O177

**One knowledge file per NPC, or per NPC and region?** · *Open since 2026-11-29 (proposal 0006 §12) · Decided by the owner 2026-11-30, as recommended*

**Question and options** (proposal 0006, §4.1):
(a) **Recommended.** One per NPC: one place to read, review and diff; what changes with place is a `region()`
criterion or a stage's `during()`. (b) One per NPC and region, for NPCs whose stages take them across regions. (c) One
per NPC, split by region only past the 16 KB cap.

**Recommendation.** (a), as marked.

**Decision.** (a), with the other nine, as recommended.

**Owner's words.** "accept all 10, and yes I forgot to add there will be memories and event that happen, which are something the NPC lives through or player causes them, I also like that there is news and rumors. I like this design." (question dialog, 2026-11-30).

## O178

**Quest knowledge: in the NPC's file, or the quest's?** · *Open since 2026-11-29 (proposal 0006 §12) · Decided by the owner 2026-11-30, as recommended*

**Question and options** (proposal 0006, §6):
(a) **Recommended.** The NPC's own part in its questline in its own file (its stage track in its persona file); what
others know of a questline from the track's `heard` lines (MEM §12.2) and from library entries they link. (b) One file
per questline holding every NPC's segments about it. (c) Everything in the NPCs' files, the tracks' `heard` lines
copied to each listener.

**Recommendation.** (a), as marked.

**Decision.** (a), with the other nine, as recommended.

**Owner's words.** "accept all 10, and yes I forgot to add there will be memories and event that happen, which are something the NPC lives through or player causes them, I also like that there is news and rumors. I like this design." (question dialog, 2026-11-30).

## O179

**A segment several NPCs share** · *Open since 2026-11-29 (proposal 0006 §12) · Decided by the owner 2026-11-30, as recommended*

**Question and options** (proposal 0006, §4.3):
(a) **Recommended.** A library entry, linked by each NPC with its own criteria and certainty: one place to fix it.
(b) Group files (`knowledge/groups/<id>.toml`, such as the grassland's merchants), included by their members. (c) A
copy in each file, with a lint for drift.

**Recommendation.** (a), as marked.

**Decision.** (a), with the other nine, as recommended.

**Owner's words.** "accept all 10, and yes I forgot to add there will be memories and event that happen, which are something the NPC lives through or player causes them, I also like that there is news and rumors. I like this design." (question dialog, 2026-11-30).

## O180

**An NPC's mistaken belief** · *Open since 2026-11-29 (proposal 0006 §12) · Decided by the owner 2026-11-30, as recommended*

**Question and options** (proposal 0006, §4.3):
(a) **Recommended.** A personal segment `over` the library entry or part, held as `belief`, with its own text (§4.3);
a mistake many share is a library entry of its own, linked as belief. (b) A belief mark on the link, with a short note
added to the library's text. (c) The library holds each common error beside the truth, and links choose between them.

**Recommendation.** (a), as marked.

**Decision.** (a), with the other nine, as recommended.

**Owner's words.** "accept all 10, and yes I forgot to add there will be memories and event that happen, which are something the NPC lives through or player causes them, I also like that there is news and rumors. I like this design." (question dialog, 2026-11-30).

## O181

**A Recall line before every reply, in the same call; and better prompt design and structure** · *2026-11-30 ·
Decided by the owner*

**Question.** Put to the owner after C11's tests of 2026-11-30 (WHY§821 to §825): Kalé's models played along with a
question's false premise ("remember the ring I gave you?") whatever the memory block's wording, yet caught it when
asked to check. **Options:** (a) one call: the assembled dialogue prompt ends by asking for one line beginning
"Recall:" (what the Tarnished's line takes for granted, and whether the persona's memory holds it), then the reply,
the speech pipeline dropping the Recall line before anything is shown (WHY§825: 18 of 18 and 14 of 18 refused, no
harm found on honest questions, about 20 tokens and 0.16 s a reply); (b) two calls on one prompt: a check call, then
a "no memory" note at the prompt's end (more refusals on the 26B model, but a true memory lost where the check is
wrong); (c) a question on the target selector's decision call (a 3B decision model read the record too loosely).

**Decision.** (a), and the prompt's design and structure to be improved further.

**Owner's words.** "then we will go with route A and improve prompt design and structure." (in chat, 2026-11-30).

**Follows from.** O86; O155; WHY§821 to §825.

*Note, 2026-11-30, later.* The owner keeps route A as tested, with no further tuning now: "I'd say those figures we have
for route A prompt are pretty good for now, after lore and other systems we implement, the prompts will expand, so we
will need to make more adjustments in future anyway." The Recall line is built as tested; C11 and C14 are measured
again when the prompt grows (Lore's move of the pilot to segments, the assembly by schemas and decorators), and the
prompt's design and structure are reviewed then.

*Note, 2026-12-25.* The owner's reading of the prompts asked for the line shorter, or gone. Measured on their two models
(WHY§1870): gone, both agree to what never happened; in few words ("the few words above that answer this", or
"nothing") it holds as well as before, and the first word comes 0.13 to 0.16 s sooner. The short line ships.

## O182

**The twenty-fifth read round: the menus' bits, the mount, the camera, a spirit and an NPC invader** · *2026-12-04 ·
Decided by the owner*

**Question.** Put to the owner by the Lodestar session for its twenty-fifth read-only round (relayed in its message
120), after round 24 (WHY§826 to §833) and in the order WHY§833 set for v0.4: the round's tasks; new readings and new
numbers in the report; and whether an NPC invader is within easy reach offline.

**Decision.** As recommended, with the invader:
- **The tasks** (about 15 minutes, no death and no level): stand at a grace where a spirit can be summoned nearby; the
  main menu, the map and the Equipment page, each opened and closed; mount and dismount twice; four camera steps of 10
  to 15 s (stand still with the camera untouched; turn the camera slowly one full circle to the right; look up as far
  as it goes, then down; walk straight ahead with the camera untouched); summon a spirit and stay near it for 15 s;
  stand near an NPC invader for 15 s once it has appeared, the player stationed near one beforehand; quit.
- **New reading and new numbers:** the camera's object and what it points to, up to some 64 KiB, once a second in the
  camera's steps, for its matrix; the first 4 KiB of the characters manager, for where a summoned spirit is listed; in
  the report where the matrix and the summon's entry lie, yes-or-no counts that test WHY§812's reading, and the kind
  number of the characters near as counts by kind; never a position or a direction.

**Owner's words.** "Yes, as described (Recommended)" (the tasks); "Yes, read and write it (Recommended)" (the readings
and numbers); "yes I can do that, I'll station the player character near to one such location so I won't spend much
time with the task." (the invader) (question dialogs, 2026-12-04). On round 24's seat at a grace, asked what the
screen showed: "what was task 24 about?"; Lodestar explained, and the reading stays open (WHY§827).

*Later, 2026-12-04 (to Lodestar, by question dialog):* asked again, outright, about the list search, which reads the
first 4 KiB of the characters manager and the first 1 KiB of up to 48 objects it points to, every two seconds, only
while a character of an unusual kind is near, the owner first asked back: "Is an invader read the same as a summoned
spirit? Should we do a separate task for each?" Told that both are read by their kind number and each has its own task,
the owner answered: "Yes, read them too (Recommended)".

**Follows from.** O111; O143; O168; WHY§812; WHY§827; WHY§830; WHY§833.

## O183

**The Recall line in AI › Requests, with Developer views alone?** · *2026-12-04 · Decided by the owner: none of
the three; the call's payload visible to every player (proposal 0007)*

**Question.** O181's Recall line is the model's own check before its reply, which the speech pipeline drops: never
shown in game, never in NpcSaid, a memory or the journal. v0.3 slice 13 (WHY§843) keeps it, cut within 600 bytes, on
the reply's entry in the calls record, and AI › Requests shows it in the row drawer only with Developer views
(`debug.panel`, off by default). That is unshown model text on a page whose rule is "no prompt or unshown text, ever"
(PAGES §3 invariant 1, §4.6.2; PV4), so it needs an exception, as Workshop has one for prompts (SP8). It is never in a
log, a report, a search or a file. **Options:** (a) keep it as built: AI › Requests' row drawer, Developer views alone,
a written exception to invariant 1 and PV4; (b) move it to Workshop (the browser alone, Developer), the one page that
already shows what players never see; (c) show it nowhere: kept in memory for the tests and the reply's trace only.
**Recommended:** (a), since a Developer looking at a reply's call wants its check beside it, and nothing leaves the PC.

**Owner's words.** "Is this part of the dialogue prompt or another payload? If either of those, then it should be
visible to the user." Told that the Recall line is the reply's own payload and that the prompt is shown today only on
Workshop with Developer views: "Prompts visible too", the option that read "Make both the prompt and the Recall line
visible to every player in the call's details, not only in Developer mode. That is a wider change to the pages' rules;
I would write it up as its own proposal first." (question dialogs, 2026-12-04).

**Outcome.** Neither (a), (b) nor (c): a call's payload, what was sent and what came back with its Recall line, is to
be shown to every player in AI › Requests' call details. Proposal 0007 works it out and asks O184 to O187; until they
are decided the build keeps slice 13's Developer-only drawer column, and PAGES' rules stand as written.

*Later, 2026-12-04 (the owner, in chat):* "Just make EldenNet show the payloads. Prompts as sent and full response as a
payload. Just like SkyrimNet does." So the form is the plainest: each call's prompt exactly as sent and its full
response exactly as received, whole, on a page of their own, AI › Payloads (a list of the calls and the chosen call's
payload, GraceUI's master and detail, D215, as History › Conversations has it), in both views and with no gate. This
replaces proposal 0007 §4's drawer section, its folded blocks and its marks, and needs nothing new of GraceUI. O184,
O185 and O186 stand; O187's whole answer is the full response as received.

**Follows from.** O181; PV4; PAGES §4.6.2; SP8; WHY§843.

## O184

**Proposal 0007: which calls show their payload?** · *2026-12-04 · Decided by the owner*

**Question.** Proposal 0007 §4 shows a call's payload in AI › Requests' row drawer. **Options:** (a) every call:
conversation replies, own lines, barks and their pools, memory jobs, decisions and the self-test; (b) conversation
replies alone. **Recommended:** (a), the owner's "or another payload": every call the record lists is a payload.

**Owner's words.** "Every call (Recommended)" (question dialog, 2026-12-04). **Outcome.** (a): every call the record
lists shows what was sent and what came back.

**Follows from.** O183; proposal 0007 §2, §4.

## O185

**Proposal 0007: the spoiler guard on a payload** · *2026-12-04 · Decided by the owner*

**Question.** A prompt is grounded on the playthrough (O86), but it also carries what the NPC keeps from the Tarnished:
its private self (block 3), its affairs and what it knows (blocks 5b and 7), and the unlock text of a stage the player
has reached without hearing it. **Options:** (a) a "may contain spoilers" confirmation once a session, and the
Spoilers ribbon while the section is open, as Workshop's (SP8); (b) no guard; (c) with Developer views alone, as
today. **Recommended:** (a): the player sees it whenever they wish, and is told once what it may hold.

**Owner's words.** "No guard, the payloads are supposed to he seen 100%, the user can show now the check." (question
dialog, 2026-12-04). **Outcome.** (b): no confirmation and no Spoilers ribbon; the section opens like any other part of
the drawer.

*Later, 2026-12-04 (the owner, in chat):* "I was going to write that payloads are supposed to be seen 100%, fully. The
user can decide not to check." That is the owner's meaning of the words above, which a typing slip garbled; the outcome,
(b), stands.

**Follows from.** O183; proposal 0007 §4, §6; SP8.

## O186

**Proposal 0007: in which views?** · *2026-12-04 · Decided by the owner*

**Question.** **Options:** (a) both, in game and in the browser, as every page of EldenNet's; (b) the browser alone,
where long text reads more easily. **Recommended:** (a), since the pages are one set in both views (PAGES §3).

**Owner's words.** "In game and browser (Recommended)" (question dialog, 2026-12-04). **Outcome.** (a): both views.

**Follows from.** O183; proposal 0007 §4; PAGES §3.

## O187

**Proposal 0007: the answer as it came, or only its Recall line?** · *2026-12-04 · Decided by the owner*

**Question.** **Options:** (a) the whole answer as it arrived, with the Recall line and each removal of the speech
pipeline marked, beside what was shown; (b) only the Recall line beside what was shown. **Recommended:** (a): it is
the payload that came back, and it shows why a line was cut or regenerated.

**Owner's words.** "Whole reply (Recommended)" (question dialog, 2026-12-04). **Outcome.** (a): the whole answer as it
arrived, the Recall line and each removal marked, beside what was shown.

**Follows from.** O183; proposal 0007 §2, §4; NPC §8.2.

## O188

**Proposal 0008: adopt memory criteria?** · *2026-12-04 · Decided by the owner*

**Question.** Since proposal 0006 step 2 every criterion that opens an NPC's knowledge reads the playthrough; none reads
what has passed between this NPC and this Tarnished, so a unit is as open at a first meeting as at a tenth. Proposal
0008 adds four atoms for the criteria of an NPC's own knowledge file, each reading a count the engine folds by rule from
stored events (MEM §2.2), never what a model wrote; every spoiler rule judges them as holding, so they only narrow.
**Options:** (a) yes, as proposal 0008 §2 and §3 have them; (b) no: knowledge stays a function of the playthrough alone,
and familiarity shows only in manner (block 8); (c) wider: criteria over keepsakes or the summary too. **Recommended:**
(a): authors can write what an NPC confides, withholds or offers by what has passed between the two, and no spoiler rule
is loosened; (c) would let a model's reading of the player's words open knowledge.

**Owner's words.** "Yes, as proposed (Recommended)" (question dialog, 2026-12-04). **Outcome.** (a): memory criteria as
proposal 0008 §2 and §3 have them; slice K7 after M3.

**Follows from.** proposal 0006 §2 (the owner's note of 2026-11-30); proposal 0008 §1 to §3; MEM §2.2, §12.

## O189

**Proposal 0008: with no memory to read, nothing remembered or never open?** · *2026-12-04 · Decided by the owner*

**Question.** With memory off, while the save's choice is unanswered, after Forget and at the start of a new journey,
there are no counts to read. **Options:** (a) nothing remembered: every count reads 0, and the NPC meets a stranger, as
block 8 already shows it; (b) never open: every unit a memory atom gates stays closed. **Recommended:** (a): consistent
with the rest of the prompt; (b) would also close `!(attacked >= 1)`, and with it everything an NPC offers a peaceable
stranger.

**Owner's words.** "Every count is 0 (Recommended)" (question dialog, 2026-12-04). **Outcome.** (a): with no memory to
read, every count reads 0 and the NPC meets a stranger.

**Follows from.** O188; proposal 0008 §3 rule 5.

## O190

**Proposal 0008: the first set of memory atoms?** · *2026-12-04 · Decided by the owner*

**Question.** Proposal 0008 §2 lists four atoms, each on a fact the store holds today: `met` (talks this journey),
`attacked` (times the Tarnished struck the NPC), `beside` (fights on the same side) and `saw_fall` (times the NPC
watched the Tarnished fall). The set is closed; a new atom is added by a decision. **Options:** (a) the four; (b) only
`met` and `attacked`, the others when a persona needs them. **Recommended:** (a): each has its fact in the store today.

**Owner's words.** "All four (Recommended)" (question dialog, 2026-12-04). **Outcome.** (a): `met`, `attacked`, `beside`
and `saw_fall`.

**Follows from.** O188; proposal 0008 §2, §3 rule 6.

## O191

**May an authored text name a place the design's documents do not name?** · *2026-12-04 · Decided by the owner*

**Question.** Lore's brief let texts name places and characters only as the design's documents already did, so B4's
first sheet described the rainy headland south of the long bridge and did not name it (question 1 of
docs/lore/reviews/B4-neighbours.md, first form). **Options:** (a) name places as the game's map names them, regions and
subareas alike; (b) name only what the design's documents already name, and describe the rest.

**Owner's words.** "I see no issues naming places, that's not a secret and player can see them on map and hear from
NPCs. It is part of Limgrave, but Limgrave is a large area, nothing wrong with naming subareas within a large one to be
specific." (B4's sheet, answered to the Lore session, 2026-12-04.) **Outcome.** (a), for places only.

**As applied** (the authoring kit's §1, docs/authoring/lore/README.md): a place is named as the map names it; a region's
name joins the public lexicon, a site's name its entry's own lexicon. A name is a name only: what the map or a caption
says about a place is still the game's text and is never copied. Characters' names stay as the design's documents spell
them. Reviewed texts keep their wording until a pass of their own (Lore's N1) rewords and re-reviews them; aliases let a
player's use of the map's names find them meanwhile.

**Follows from.** O174 (the library's categories); proposal 0006 §3; PL12. Widens Lore's brief for places.

## O192

**The cap on a character's library links** · *Open since 2026-12-04 (asked by the Lore session) · Decided by the owner 2026-12-04, as recommended*

**Question.** Proposal 0006 §5 holds an NPC's knowledge file to at most 64 linked units of the library. After six
batches of general ground Kalé links 61, and the library is 33 entries of a planned hundred files or so. A road trader
who has dealt with travellers all his life would plausibly speak to most of the spoiler-0 ground (what everyone knows),
and from here on each new batch can give him almost nothing. The cap is one constant (`kLinkedUnitsMax`,
knowledge.cpp); a turn still shows at most four always-lines and three topic lines whatever the count, so prompts do
not grow with it. **Options:** (a) keep 64: a character links only what is most its own, and the rest of the library
stays out of its mouth; (b) raise the cap to 128: links are short, the selection reads only open units, and the
per-turn caps keep block 7 at 280 tokens; (c) keep 64 and add a set of common units every profile gets by topic without
linking them ("what everyone knows"), with a persona's opt-out: a larger change, a second way for a unit to open
against O179's plain links, better judged with the roster's first batch, when 140 profiles would otherwise each link
the same basics. **Recommended:** (b) now, and (c) asked again with the roster's first batch. If (b), Lore builds it:
the constant, its lint message and test, and proposal 0006 §5's number.

**Owner's words.** Told by the Lore session "As the next step I'll raise it from 64 to 128 library lines per character
unless you say otherwise", the owner replied "carry on" (relayed by the Lore session, 2026-12-04). **Outcome.** (b),
by the owner letting the recommendation stand: a file links at most 128 units of the library (`kLinkedUnitsMax`), built
by Lore with K2 (feat/lore f7b6c37). (c), a common set every profile gets by topic, is not decided: Lore asks it
again with the roster's first batch.

**Follows from.** O179 (plain links); proposal 0006 §5; WHY§892, §901.

*2026-12-05:* option (c) is asked again, with the roster's first six files measured, as O197.
*2026-12-05, later:* the cap itself is reopened by O201: the owner's answer turns it from a count of links into how
many lines a turn shows and how they are chosen.

## O193

**What a named character is, and whom it serves** · *Open since 2026-12-04 (the owner's question) · Decided by the owner 2026-12-05, as recommended*

**Question.** The game has no faction system (SN03 §11), so race and faction are our own labels. Three places hold
them now. The type catalogue (`identity/types.toml`, O38) tags eight of its fourteen types with a race and a faction
for the settings page's allowances; its game matches stay leads until spike S1. Every generic card carries
`what_they_are` and `allegiance` in our own words, loaded and linted, and read by no prompt until generic lines are
built (S13.2.c). A named character's persona has neither: what it is and whom it serves live only in the prose of
`public.role`, `public.summary` and `private.ties`, and its links to the library's peoples entries say what it knows
of a people, not what it is. **Options:** (a) leave it: the prose is enough, and the tags stay for generic types; (b)
give the persona the cards' two fields, in our own words under the cards' lints: what it is in the first-meeting
layer, as a stranger sees it, and whom it serves in its own prompts, as it would say it to a stranger; where the truth
differs (a disguise, a hidden loyalty), the truth waits in the revealed layer behind a verified stage, as proposal
0004 §3.2 does for any later truth. Add a code-only race and faction tag from the catalogue's words, which no prompt
reads, so the settings page can group named characters with the types; (c) the code-only tags alone. **Recommended:**
(b). It costs a line or two per prompt, gives the model and NPC-to-NPC exchanges a firm footing, and keeps spoilers
where proposal 0004 puts them. If (b), the work splits as the owner suggested: the Engine session builds the fields,
their lints, the prompt line and the tag check against the catalogue; the Lore session writes the values for Kalé and
the lantern keeper now, and for every later persona and roster bio with its knowledge file, on its review sheets.

**Owner's words.** "the docs are fine, personas' race and allegiance fields (O193) you can go for it since it falls
close to your work, but let engine know" (to the Lore session, 2026-12-05; relayed by it and read in its record).
**Outcome.** (b), with the split as recommended: the Engine session builds the persona's two fields, their lints, the
prompt line and the code-only tags checked against the catalogue; the Lore session writes the values, telling the
Engine session first.

**Follows from.** O38 (types and allowances); O43 and O46 (the roster and the bio's layers, proposal 0004); O86
(positive grounding); npcs-and-dialogue §1.4.

## O194

**Who reviews the library's descriptions?** · *2026-12-04 · Decided by the owner*

**Question.** Since B2 every batch of the library and every NPC knowledge file went to the owner as a review sheet, and
its texts waited at `review = "pending"`, which the release lint refuses (PL12, KN10), until the owner approved the
sheet. B7's sheet was waiting when the owner answered without being asked a question.

**Owner's words.** "don't need to ask me about approving descriptions, my input is needed for doubts and complex
decisions" (to the Lore session, 2026-12-04, while B7's sheet waited). **Outcome.** The review of descriptions is the
Lore session's; the owner is asked only about doubts and complex decisions.

**As applied** (the authoring kit's §4 step 7, docs/authoring/lore/README.md): Lore reviews each batch by proposal 0006
§9.2's question and records the review by its sheet's name; the sheet stays each batch's record, lists every unit and
says who reviewed it, and is no longer sent for approval. The owner is asked, as a question with a recommendation, only
where there is a doubt or a complex decision: a first use of a character's name, a unit of spoiler 2 or more, a line
whose lore is uncertain or that the sources dispute, anything that bends a rule of the kit's §1, and any change of
format, cap or method. B7 was the first batch reviewed so (feat/lore 95c44d5).

**Follows from.** PL12 and KN10 (a review record before release); proposal 0006 §9.2; O191 and O192 (questions that
still go to the owner). Amends who reviews; the rule that nothing unreviewed ships is unchanged.

*Restated by the owner on 2026-12-05* (to the Lore session, after its report of B12): "looks okay, but like I said
descriptions are better of at your judgement, because you know better with your database and research capabilities, I
am for design choices and complex decisions." Read so: the judgements inside a description (a line's wording, its
level, which name stands where, a first use of a character's name) are Lore's, and so is the review of the personas'
drafted fields; the owner is asked about design choices and complex decisions. Lore's reports to the owner carry no
sample lines unless a design choice hangs on them. The as-applied list above narrows accordingly: a first use of a
name goes to the owner only where it raises a design question.

## O195

**The twenty-sixth read round: the camera through the layout, the player set, a spirit, native talk and the invader**
· *2026-12-04 · Decided by the owner*

**Question.** Put to the owner by the Lodestar session for its twenty-sixth read-only round (relayed in its message
124), after round 25 (WHY§910 to §918) and in the order WHY§917 set: the round's tasks; new readings and new numbers in
the report; the NPC invader again; and an NPC to talk to, for the native talk's signals.

**Decision.** As recommended, with the invader and a native talk:
- **The tasks** (about 12 minutes, no death and no level): stand beside a grace with a summoning spot by it; the four
  camera steps as in round 25; summon a spirit and stay near it 15 s; rest at the grace and stand up, which sends the
  spirit away, and stand 15 s; mount once for 12 s; talk to an NPC within a short walk; the NPC invader as the last
  step; quit.
- **New reading and new numbers:** the characters manager's whole object (about 128 KiB) once after each of about
  eight confirmations; the first 1 KiB of the manager's player set once a second, and the characters listed in it, up
  to 8 at 496 bytes each; in the report where things changed with the spirit, how many characters the player set holds
  and their kind numbers by task, and the ride state's own numbers by task; never a position, a name or anything of
  the character sheet.

**Owner's words.** "Yes, as described (Recommended)" (the tasks); "Yes, read and write it (Recommended)" (the readings
and numbers); "Yes, include it (Recommended)" (the invader); "yes let's do it and if possible also read their subtitles
(what they say)." (the native talk) (question dialogs to the Lodestar session, 2026-12-04).

**As applied.** The words an NPC says are the game's text and go into no report (O111's condition: nothing of the game
is uploaded or shipped). Round 26 reads the talk's signal and the line's number if the game keeps one; where a subtitle
lies in memory and how long it is, never a letter, is sought too where it costs the owner no extra task, so that
EldenNet can later read a subtitle at run time on the player's PC, as it reads names (WHY§924).

**Follows from.** O182 (round 25); WHY§917 (the order); O111 (research and what leaves the PC).

*Note, 2026-12-05.* The tasks above list one talk; the native talk the owner agreed to was the option "Yes, add two
short talks" (two steps: start talking to the NPC and stay in the conversation 10 seconds, twice; about 2 more
minutes), so the round holds two talks. The parts agreed add up to about 17 minutes (the tasks about 12, the talks
about 2, the invader about 3). The round's README says so, and says the one difference plainly: each talk lasts 12 s,
with 8 s to leave it, about half a minute more than agreed (Lodestar's message 126; WHY§943).

## O196

**May the library and the knowledge files use the personas' names?** · *Open since 2026-12-04 (the Lore session's
question, put to the owner by Lore) · Decided by the owner 2026-12-04*

**Question.** No line of the library or of an NPC's knowledge file has used a character's name yet: B2 to B9 name no
one, and Kalé's own file speaks of him without his name. The five v0.5 personas' knowledge files (S14.1.b) are next, and
by O194 the first use of a character's name is the owner's to decide. May lines of the library and of the knowledge
files use the personas' names (Kalé, Boc, Blaidd, Alexander, Patches, Varré)? **Options:** (a) plain names only, in a
character's own file and in library lines about them, each at the spoiler level where the name is learnt, with no title
or epithet of the game's; (b) names with the game's epithets too; (c) no names: every line says "a seamster", "a jar"
and the like. **Recommended:** (a). Other named figures (the demigods, the Hold's people) stay a separate question when
first needed.

**Owner's words.** "I would like to give freedom with names, make the LLM aware which part is the name and the rest is
title, and it can choose to use it or just mention name." (to the Lore session, 2026-12-04; checked against that
session's record). The question the owner saw named the six and offered plain names (recommended), names with the
game's epithets, or no names.

**Outcome.** Neither option as written: names are free for the six, and so are the game's titles and epithets for them,
on one condition. A character's data holds the name and the title apart, the prompt tells the model which part is the
name and which the title, and the speaker chooses whether to say the title or only the name.

**As applied.** (1) The Engine session adds the title beside `display_name_fallback` in the persona file, and one
line to the block that names a character, rendered only where a title is set, so prompts without one are unchanged;
it builds this with O193's fields. (2) Lore's library and knowledge-file lines use the plain name, each at the spoiler
level where it is learnt, and leave the title to the data and the speaker. (3) KN8 learns the six names from the
persona files' own names, not from the public lexicon, so each name has one home. (4) Scope, by Lore's reading: the
answer is recorded for the six; for any other named figure Lore applies the same rule when one is first needed and
tells the owner it has done so, asking only where a name is itself a spoiler.

**Follows from.** O194 (what still goes to the owner); O191 (the map's words for kinds); O43, O45 and O46 (the roster,
matched by id, and the bio's layers); a persona's `display_name_fallback`, which already holds Kalé's name for the
pages.


## O197

**A common set of library units by topic, or plain links only?** · *Open since 2026-12-05 (O192 (c) asked again by
the Lore session, which puts it to the owner) · Answered by the owner 2026-12-05 with a new direction (proposal 0009)*

**Question.** O192 left option (c) open: a set of common units every profile gets by topic without linking them, to be
judged with the roster's first batch. Six files now exist (Kalé and Boc shipped; Alexander, Blaidd, Patches and Varré
drafted), all of the grassland. Measured (2026-12-05): of 58 library entries linked, three are linked by all six and
nine by four or more; a file of 15 to 21 links shares 5 to 8 of them with most of the others. Of the 17 units that
three or more files link, 8 are a fact to some and a rumour to others, and only 3 are held alike by all their holders.
The cap presses on Kalé alone (125 of 128). **Options:** (a) plain links stay the one way a unit reaches a character
(O179), with a starting list per region in the authoring kit, copied and then judged line by line; (b) named lists
that a segment links by name, the certainty staying the segment's: a small format change, built only if a region's
files prove to link a dozen or more units alike in every respect; (c) the common set as first described, arriving
unlinked. **Recommended:** (a), with (b) kept as the remedy to propose if the roster shows the need, and (c) dropped:
what is common is little and regional, the same line is held differently by different characters, and a line no file
names would be a line nobody reviewed for that character (O86). Nothing is built for (a): the kit's list is there
(docs/authoring/lore/README.md §4.1; the measurement in docs/lore/PLAN.md part 33). The Engine agrees.

**Owner's words.** "We already have a profile for every named NPCs that make them unique, what knowledge they have is
something that should be constructed by script via their faction, history, quests (their involvements) by a smart
system. So Blaidd would be added knowledge to know what the shattering is and who was involved, who Ranni is and what
she done and her story to that point, his oath, etc." (to the Lore session, 2026-12-05; relayed by it.)

**Outcome.** Neither option as written. Links are no longer written one unit at a time: a deriver builds each
character's linked set from what its profile says it is (home, where it has been, people, faction, calling, ties,
quests) and from an audience that each library entry names, and every unit still opens only on its own criteria
(O86). The Lore session writes the design as proposal 0009, with three questions for the owner: where the derivation
runs (O199), what becomes of the hand-made links (O200) and the cap of 128 linked units (O201, after O192). Until
0009 is decided the files stay as they are: plain links (O179), written and reviewed by hand. A first measurement
outside the repository, on the sixteen hand-made files: one audience line per entry and some eight membership words
per profile give back 84% of the hand links (93% to 100% for fourteen of fifteen; the merchant 49%), agree on fact or
rumour for 86% of those, and give each character two to three times as many units.

**Follows from.** O192 (c); O179 (plain links); O86 (positive grounding); WHY§970.

## O198

**How does a region's own ground at spoiler 1 open for a Tarnished standing in that region without the progress
its criterion asks for?** · *Open since 2026-12-05 (asked by the Lore session, which puts it to the owner) ·
Decided by the owner 2026-12-05, as recommended*

**Question.** The library's level-1 ground about a region opens on `runes >= 1` (or `>= 2`), a stand-in for "the
journey is under way", written as that region is told of from the grassland. But a Tarnished can stand in the lake
country with no Great Rune (the cliff path past the castle), and on the plateau too. For that player every local's
level-1 ground stays shut while they stand in it: a character at the foot of the manor's hill cannot say where the
manor is. It errs on the safe side, never the unsafe one, and leaves locals thin for exactly the players who went
round. The library may not use `region()` today (proposal 0006 §4.4), and there is no atom for "has set foot in".
**Options:** (a) as now, the library's criteria alone: safe and simple, and a local says only spoiler-0 ground to a
player who came round; (b) a `places` entry in the library may name its own region as one more criterion,
`region('liurnia')`: any one criterion opens a level, so the line opens while the talk is in that region, for
whoever links it; grounding by where the player stands, no new saved state, one lint (only in `places`, only the
entry's own region); (c) a new latch, `reached('liurnia')`, true once the Tarnished has first set foot there, so
the line stays open after they leave; it needs a saved set of regions reached, or a verified flag per region.
**Recommended:** (b): the smallest change, it follows O86 (the prompt holds what is safe where the player is), and a
line about a place the player is standing in spoils nothing. (c) is better still for talk elsewhere afterwards, and
can follow if the Playthrough state ever keeps regions reached. **The Engine agrees:** (b) is one parse rule in the
knowledge loader (`region()` in the library only in a `places.<key>` entry whose key is a region of regions.toml,
and only that key), with the evaluator unchanged (a region not yet known reads as shut); block 7 is outside the
cached prefix, so the rule against `region()` in a `self` segment stays as it is. Regions are matched by key alone:
the academy and the castle on the grassland are regions of their own, so a lake-country line does not open inside
the academy. Meanwhile Lore writes the lake country's ground with today's criteria; a criterion can be added to an
entry later without touching its text.

**Owner's words.** "go with b" (to the Lore session, 2026-12-05, on reading the three options with (b) recommended;
relayed by it).
**Outcome.** (b). A `places.<key>.*` entry in the library may name its own region, `region('<key>')`, as one more
criterion, and only that key, a region of regions.toml; every other library entry and every `self` segment still
refuses `region()`, and the evaluator is unchanged. The rule is for places alone: entries outside `places` keep
their progress criteria. The Lore session builds the parse rule with its lint and tests on its own branch, at its
offer, and adds the criterion to the region entries at level 1 in the same change (B11's, B16's and B17's `places`
entries), with the unlock golden; the Engine session reviews and merges it.

**Follows from.** O86 (positive grounding); proposal 0006 §4.4; MEM §5.1 (the levels); WHY§984.

## O199

**Where does the derivation of a character's knowledge run?** · *Open since 2026-12-05 (asked by the Lore session
in proposal 0009 §6, which puts it to the owner) · Decided by the owner 2026-12-05, as recommended*

**Question.** O197's answer has a deriver build each character's links from what its profile says it is
(`[belongs]`) and whom each library entry is known to (`audience`), proposal 0009 §2. The deriver can run in the
engine at load, or as a tool that writes the links into each character's file.
**Options:** (a) at load, in the engine: one source of truth; a plugin's or a player's override character is served
the same way; the golden per character is the checked-in record of the result; (b) a tool that writes the links
into each file, checked in: the links can be read in the file itself, but they go stale with every library change,
and a plugin author must run the tool.
**Recommended:** (a). **The Engine agrees:** a load-time pass beside the knowledge loader's link check, with the
golden per character as the review surface (0009 §3 rule 5); nothing in the turn changes.

**Owner's words.** "In the engine, at load (Recommended)" (to the Lore session, 2026-12-05; relayed by it).
**Outcome.** (a). The deriver runs in the engine at load, beside the knowledge loader; a plugin's or a player's
override character is served the same way, and the golden per character is the checked-in record of its result.

**Follows from.** O197; proposal 0009 §2.3; O192; O65 (content plugins).

## O200

**What becomes of the hand-made links once a deriver builds them?** · *Open since 2026-12-05 (asked by the Lore
session in proposal 0009 §6, which puts it to the owner) · Answered by the owner 2026-12-05: neither option*

**Question.** Sixteen character files hold links written by hand today (twenty-five with P5's nine). With a deriver
most of them would be given by the rules.
**Options:** (a) keep only what the rules do not give: a character's file holds its own lines, its exceptions and
its refusals; the files shrink, and the golden proves that nothing was lost; (b) keep them all beside the derived
ones: nothing to migrate, but two ways to say the same thing, and the drift proposal 0009 §1 describes stays.
**Recommended:** (a). **The Engine agrees:** the migration is checked by the golden per character, which must not
change except where the sheet says why.

**Owner's words.** "the logic should be able to build the whole knowledge of each important NPC by itself, "what
rules don't give" shouldn't be a thing, that's an issue." With it the owner sent the morning's direction again, word
for word: "We already have a profile for every named NPCs that make them unique, what knowledge they have is
something that should be constructed by script via their faction, history, quests (their involvements) by a smart
system. So Blaidd would be added knowledge to know what the shattering is and who was involved, who Ranni is and what
she done and her story to that point, his oath, etc." (to the Lore session, 2026-12-05; relayed by it).
**Outcome.** Neither (a) nor (b): one mechanism, and no remainder. Every important NPC's whole knowledge is built by
the deriver from what its profile declares (its faction, history, quests and ties: its involvements) and whom each
library entry is known to; there is no hand link, no hand exception and no refusal list. What one character alone
knows (an oath, an errand) is an entry of the library too, reached through an involvement the profile declares.
Where the rules give a wrong result, the rule or the entry's audience is corrected, never the character's list.
Lore revises proposal 0009 to say so; the files read today stay as they are until its revised text is agreed.

**Follows from.** O197; O199; proposal 0009 §1, §3.

## O201

**What becomes of the cap of 128 linked units a character (O192)?** · *Open since 2026-12-05 (asked by the Lore
session in proposal 0009 §6, which puts it to the owner) · Answered by the owner 2026-12-05: neither option*

**Question.** The Engine session confirms that 128 guards nothing in the engine's structure: it is one check at
load. The prompt is guarded elsewhere and unchanged (block 7 shows at most four standing lines and three by topic,
and at an equal score a character's own line wins). O192's reason was review: every link was a line someone had
read for that character. With a deriver, what is reviewed is the rule and the golden.
**Options:** (a) keep 128 for links written by hand; bound derived links at 512 a character; and add a lint that
reports how many units are open at once at each fixture state: the hand-made part stays small enough to read, and
the count that the turn's selection really sees is watched; (b) keep 128 for everything and let the deriver drop
the furthest paths first: smaller sets, but a widely travelled character silently loses rumours as the library
grows.
**Recommended:** (a).

**Owner's words.** "that sounds like a lot, how many token would that be? should we also introduce an automatic
context driven knowledge prompt injector with schema and decorator logic (what SN does)? We could have a full
knowledge set built for every important NPCs, which will be part of their profile and then EldenNet would pick up to
10 (default) that are most relevant to the ongoing subject and the situation/event. For that, we need very
sophisticated knowledge system with references for each entry in the system so that EldenNet can pick them on the
fly reliably. Let Engine know about this." (to the Lore session, 2026-12-05; relayed by it).
**Outcome.** Neither (a) nor (b): the count of linked units stops being the question. Each important NPC holds a
full knowledge set, built by the deriver (O200) and part of its profile; none of it is in a prompt but what a turn
picks (a unit is about 23 tokens; a set of 54 to 106 units is about 1,300 to 2,500 tokens held by the engine, and
today's pick of four standing lines and three by topic about 165). A picker, context-driven as SkyrimNet's knowledge
injection is, chooses up to ten lines a turn by default, a setting, by the ongoing subject and the situation or
event; every library entry carries references, a closed list of the subjects it is about, so that the pick is made
on keys and is reliable. Selection still only chooses among what is open (O86, O173). The picker's design is
written by the Lore session with the Engine session's part (what a turn carries, block 7's budget, the setting),
and its own questions go to the owner from that text.

**Follows from.** O192; O197; proposal 0009 §4, §6.

**Note, 2026-12-24.** The bound at load of what the deriver may give one character goes from 512 to 768 with the library's
next set, for its best-informed member would stand at 519. It is our own bound against a broken rule, not a limit the
owner set, and a turn's pick shows no more lines than before.

## O202

**Does the pick of a turn's knowledge lines (proposal 0010) match by keys and rules, or by embeddings as SkyrimNet
does?** · *Open since 2026-12-05 (asked by the Lore session in proposal 0010 §5)*

**Question.** O201 asks for a picker that takes up to ten knowledge lines a turn, by the ongoing subject and the
situation, on references every entry carries. Proposal 0010 turns each turn's context into subject keys (the talk,
through the lexicon and aliases; the region and site; the event that prompted the line; who is near; the speaker's
active stage) and scores each open unit by the keys it shares with them. What scores the match?
**Options:** (a) keys and rules: every entry's references and the situation's keys are matched by rule; the same
lines on every PC, nothing to download, pinned by a golden, and each choice can be explained; it needs the
references to be kept well, which the load checks enforce; (b) embeddings: a small model scores each line against
the talk, so a line whose words differ from the question's can still be found; but it must ship or be downloaded,
its scores differ between machines and versions, no golden can pin it, and it knows nothing of the situation unless
that is turned into text. Either way the pick only chooses among units already open (O86, O173).
**Recommended:** (a), with embeddings left as a possible later option beside the rules.

**Follows from.** O201; proposal 0010 §2.2, §3, §5.

**Owner's words** (2026-12-05, to the Lore session, relayed by it): "SN uses embedding model for memories as far as I
am aware, not sure about knowledge entries, I believe that is scripted by engine. double check with Engine agent.
You, Engine agent and me, can evaluate what would be best arrangement for EldenNet, Knowledge entries come supplied
with EldenNet with their references, and in contrast memories don't exist until something happens that creates them,
so those need to be made on the fly (aka embedded with tags and references so they can be recalled at the right
moment into prompt)." Still open: the owner asks the Lore and Engine sessions to weigh the arrangement with them. The
fact checked (WHY§1009): in SkyrimNet, who may know a knowledge entry is a scripted condition per NPC; an
always-inject entry shows whenever it passes; every other entry surfaces only through an embedding search.

*Note (2026-12-05).* Weighed by both sessions and put to the owner by the Lore session: proposal 0010 §5 holds the
arrangement both propose, as (a): knowledge by keys and rules now; the same keys stamped by code on each memory as it
is made, from the ids of the events it cites (MEM §2.3); one situation feeding two selections (block 7's knowledge,
block 8's memories), never merged; embeddings a later local option for free talk only, off by default, never deciding
what is open. (b) is embeddings from the start, as SkyrimNet has them.

*Note (2026-12-05, later).* **Owner's words** (to the Lore session, relayed by it): "how will EldenNet embed the
memories that are generated? is it necessary, can't we just ask the memory model itself to generate with
tags/references and then also embed? Script based recall engine should be fine for knowledge." So the knowledge half
is **decided: (a), keys and rules** for the pick of a turn's knowledge lines. The memory half stays open, with the
Engine session's answer put to the owner through the Lore session: the memory model already writes each keepsake with
references and tags (it cites the job's numbered evidence lines and picks its tags and emotion from closed lists; code
sets who, where and what kind from the cited lines, MEM §2.3, §3.6 step 6); subject keys are stamped by code from the
lines each keepsake cites; embedding is not needed in v1 (the journal is sent whole) and could come in v1.x as an
optional `embeddings` slot in the player's preset (O88), a third search in SceneRecall (MEM §4.5) beside the keys,
never instead of them. Recommended: keys now, the embeddings slot after SceneRecall's first measurement (WHY§1014).

*Note (2026-12-05, later still).* The memory half **decided: later, optional**. Put to the owner by the Lore session as
both sessions' view, with the question "Should an embedding search be added at all?" and three options (later and
optional, recommended; an optional slot from v1; never). **Owner's answer** (relayed by the Lore session): "Later,
optional (Recommended)", the option described as: "v1: tags, references and subject keys only, no embedding model. In
v1.x, when memories outgrow the journal, recall uses keys plus text search; an optional 'embeddings' slot in the
player's model preset (off by default) is added only if testing shows misses that embeddings would fix." So O202 is
decided in both halves: knowledge and memories by keys; a keepsake's `keys` set by code from the lines it cites, each
talk line stored with the keys its turn's pick resolved (MEM §2.3); no embedding model in v1.

*Later (2026-12-27, O283, O284):* for memories, embeddings are wanted now, no longer "later, optional". The
encyclopedia's entries stay picked by keys and rules, as decided here.

## O203

**A country known only as told, in a character's [belongs]: a third list, `heard`?** · *Open since 2026-12-05
(asked by the Lore session with sheet P7)*

**Question.** [belongs] can say a country is a character's own (`ground`) or seen at first hand (`been`); both give
that country's places as fact. Two of the next eight characters know their country only as it was told to them: one
is blind, one lies sick and cannot walk. Their notes have those lines as hearsay; the tables give them as fact (10
lines).
**Options:** (a) add a third list, `heard`, of countries known only as told: the place rule then gives their places
as rumour; a small addition to the format, the deriver and the lint; (b) leave the format as it is and accept fact
for those lines.
**Recommended:** (a). It says what is true of them, costs one list and one rule, and a later character who has only
heard of a country (a prisoner, a child) will need it too.
**Status.** Open; nothing waits on it: the tables of sheet P7 stand until it is answered.

*Note (2026-12-06).* **Decided: (a), a third list, `heard`.** **Owner's words** (to the Lore session, relayed by
it): "As for O203, go with option a". The Lore session builds it on its own branch: `heard` in the [belongs] reader
and its spec, the deriver, the checks, the explain tool, their tests, proposal 0009 and the guide. Of the eight
characters landed the same day (engine d3286a77), the blind one's and the sick one's tables change with it: each
`ground` emptied and its country moved to `heard`. No other shipped profile needs it (WHY§1054).

**Follows from.** O199, O200; proposal 0009 §2.3; Lore's sheet P7.

## O204

**Room in the prompt for the ten knowledge lines.** · *Open since 2026-12-06 (asked by the Lore session, with its
measure of block 7 after the switch)*

**Question.** O201 set the pick at up to ten lines a turn. Block 7, where they go, was sized at 280 tokens for seven
shorter lines, so wherever the talk touches much the prompt keeps three or four and trims the rest (24 of 46 prompts in
the recall set). Fitting the ten costs about 70 tokens more on such a turn, 224 at the most measured.
**Options:** (a) raise block 7's room from 280 to 520 tokens and the prompt's hard cap by the same 240 (3,500 to
3,740); the usual target of 2,800 stays. (b) Keep 280, and say plainly that the default gives about four lines; the
setting's ten is then a ceiling seldom reached. (c) Raise block 7 to 520 and take the 240 from the history block's 840,
so the hard cap stays.
**Recommended:** (a). It is what O201 asked for, at about 3% more on a full turn; (c) trades it against the
conversation's own history, which matters more to a reply than a tenth lore line. The Engine session agrees: the hard
cap and a reply's 140 tokens then come to 3,880, still inside a 4,096-token context, and the caps' sum (3,490 today,
3,730 then) stays under the hard cap, as dialogue_prompt.hpp's static_assert requires.
**Status.** Open; nothing waits on it.

*Note (2026-12-06).* **Decided: block 7 at 1,000 tokens for now**, wider than any option put. **Owner's words** (to
the Lore session, relayed by it): "We can raise token cap to 1k for now. As long as the full dialogue prompt is around
a few thousand tokens in average for a new NPC prompt (without extra memories, etc.) I don't care yet. If the prompt
gets too long we can trim back later and optimise. For now make sure we have enough window to work with during
development." The Lore session builds it in dialogue_prompt.hpp: block 7 from 280 to 1,000 tokens, and the target
(2,800 to 3,520) and the hard cap (3,500 to 4,220) raised by the same 720, so the wider block does not make the target
trim the history sooner; the caps then sum to 4,210, under the hard cap. The Engine session's sentence above no longer
holds: the hard cap and a reply's 140 tokens come to 4,360, past a 4,096-token context, so a model server needs a
context of 8,192 tokens for now (WHY§1055). Block 7 and the caps are to be trimmed back once the model runs show what
the lines are worth (WHY§1054; roadmap S14.1.j).

*Note (2026-12-06, later).* **When to trim: not before an alpha.** **Owner's words:** "we do want to optimise token
usage and minize it without big trade offs in quality or coherence. However, we are currently in deep development
stage and we don't even have an alpha. So we are not at a stage to look at optimising prompt token count and testing."
Token use is still to be kept low without large losses of quality or coherence, but measuring and trimming the prompt
waits until EldenNet has an alpha (WHY§1057).

**Follows from.** O201; proposal 0010 §2.4; WHY§1030, WHY§1042, WHY§1050; NPC §7.3; DESIGN §8.3.

## O205

**What EldenNet does about a model server's context size.** · *Open since 2026-12-06 (raised by the Engine session
when it took up the later engine change of WHY§1055)*

**Question.** Since O204 a turn needs a model context of 4,360 tokens: the prompt's hard cap of 4,220 and a reply's 140.
Ollama's default context is 4k on a PC with under 24 GiB of video memory, and its OpenAI-style route, which the engine
uses for chat, cannot set the context size (WHY§1056). So the engine cannot raise it on Ollama by itself.
**Options:** (a) warn and guide: AI › Models' self-test reads llama.cpp's context and warns when it is under 4,360,
and for Ollama shows how to raise it (Ollama's own settings, or `OLLAMA_CONTEXT_LENGTH`); (b) the engine sets it:
Ollama's chat moves to Ollama's own `/api/chat`, which takes `num_ctx` on every request, a second wire format to build
and test; (c) warn now, and keep (b) on the roadmap for if testers struggle.
**Recommended:** (a). A small change on one wire format, and the player stays in charge of their memory use.
**Status.** Decided, 2026-12-06.

*Note (2026-12-06).* **Decided: none of the options; EldenNet handles no context limits.** **Owner's words:** "I don't
care about those limits, if a provider host can't accomodate context then the user will get a simple error. It's not
EldenNet's issue some providers won't accomodate required capacity." The engine neither reads, checks nor sets a
server's context, and WHY§1055's later engine change is dropped. A server that refuses the prompt answers as any
refused request does (a 4xx is a bad request, shown as its plain error); trimming block 7 and the caps back later
(O204) stays (WHY§1057; roadmap S14.1.j). The owner, again the same day: "if the prompt becomes too large for
server's context length, then the user needs to set it higher. It's up to the user to decide how much tokens are the
limit and if EldenNet's workflow fits thay standard. The user can always choose not to use EldenNet."

**Follows from.** O204; WHY§1055, WHY§1056; ARCH §11.3, §11.4.

## O206

**Wiki research as the source of spoiler levels 2 and 3 until alpha testing** · *2026-12-06 · Decided by the owner
(relayed by the Lore session)*

**Question.** At spoiler 2 or more a unit opens only on a flag verified in game (O173; MEM §6.3), and the content
behind it (library entries, the eight characters first met at level 2, the stage tracks' knowledge, what a quest's
steps reveal) waited for S6's run in game before it was written (roadmap S14.1.b, c, d). The Lore session explained
this to the owner; no options were put, and the owner ruled.

**Decision.** The Fextralife wiki is reliable enough to build spoiler content on until alpha testing. Levels 2 and 3
are written now from wiki research, in our own words and researched to the depth the owner asks, and no longer wait
for S6; the check in game moves to alpha testing. What `verified` means in the flag catalogue does not change: the
wiki gives a quest's steps and their order, never a flag id, so ids stay leads (ER07; O48) until seen in game. An
alias not yet verified still evaluates Unknown at run time, and KN6 still reports its units inert, so such content
is built and tested against the fixture states now and opens in the game as alpha testing verifies each flag.
Opening leads in a development build before then would be a switch in the engine and a question for the owner; none
is asked.

**Owner's words.** "Fextralife wiki database is pretty reliable, should be okay to build upon for our spoilers until
alpha testing. Just make sure you investigate and research all lore, characters, quests, etc. to required depth." (to
the Lore session, 2026-12-06, relayed to the Engine session the same day)

**Follows from.** O173, O86, O48, O111; MEM §6.3; proposal 0006; WHY§1063.

*Note (2026-12-06, O209).* "What `verified` means does not change" is amended the same day: the game now reads
every catalogued id from research, verified or not, and `verified` records a check in game without gating anything.
The wiki research stands as the content's source; alpha testing corrects a wrong id in the catalogue.

## O207

**What opens spoiler level 2, the middle of the journey?** · *Open since 2026-12-06 (asked by the Lore session with
batch B18)*

**Question.** Level 1 opens with one Great Rune held, or on the spot in a unit's own region (O198). Under O206 levels
2 and 3 are now written. A level-2 line that a world stage's news proves waits for that news and is told as past
(WHY§1066). What opens the rest of level 2?
**Options:** (a) two Great Runes held: one rule, the same the capital's gate asks, sometimes a little early (a
Tarnished may hold two before reaching the places a level-2 line tells of); (b) a flag for each place reached (ER07
§2.2's 130 to 140, Farum Azula's by elimination only; the plateau has no lead), more exact, but each shut until alpha
testing verifies it (O206).
**Recommended:** (a) now, with the place flags added beside it as they are verified. The Engine agrees: (a) needs no
engine change, as the rune flags (181 to 187) are already in the catalogue for level 1 and are one family to verify
in alpha testing; the place flags are catalogued as leads either way. Batch B18 uses (a) meanwhile.
**Status.** Open; nothing waits on it: B18 stands on (a) until it is answered.

**Follows from.** O198, O206, O173; WHY§1066; sheet B18.

*Note (2026-12-06).* **Decided: neither option alone; levels 2 and 3 each open on several conditions together.**
**Owner's words:** "but the problem is that the player can skip a lot of content until he collects two great runes.
Pretty much all the way to mountaintop of giants (the giant boss), correct? I think this should be added more than
one condition. That way we'd have better control over how far the player can progress before higher tier spoilers
are unlocked." The Engine answered that without a second rune the far end is the capital's gate (the capital needs
two, and the way to the mountaintops opens after its king falls), but that the middle can be roamed on one rune or
none and two can come early, so a rune count alone is too coarse either way. It put the shape as a question, which
the owner answered the same day: "Runes + place reached (Recommended)" (question dialog).
**Outcome.** Level 2 opens on two Great Runes held and the place the line tells of reached, or its event seen (a
boss fallen, a world stage's news); a line about no one place needs the plateau reached instead. Level 3 opens on
the capital's king fallen (his kill flag) and its own place reached, or the mountaintops for a line about no one
place; or, as at level 2, on its event seen, since what the Tarnished has seen spoils nothing (the Engine's
reading). "Reached" is a new latch kept with the playthrough: the regions the Tarnished has stood in, by our own
region reading, with no game flag (O198's (c)). The Engine session builds the latch, a `reached('<key>')` criterion
and a lint for the two floors; the Lore session moves B18's criteria to the rule. A legacy dungeon's first-visit
flag (WHY§1068) may stand beside its region as a second witness once verified. (WHY§1069; roadmap S14.1.m.)

*Note (2026-12-06, later).* **Amended: a third condition, the event that opens the part of the game.**
**Owner's words:** "And I would also add boss to O207, or rather the event that unlocks that part of the game."
**Outcome.** Each region has a gate in `knowledge/floors.toml`: the event that opens its part of the game, a boss
fallen or a way opened, saved in the game's own flags; a part open from the start is marked open. A place counts as
reached only once the Tarnished has stood there and its gate's event has been seen, its flags verified, so level 2
asks two Great Runes, the place reached and its gate, and level 3 the capital's king fallen, the place reached and
its gate; the event the line tells of still opens it alone. Standing there now (`region()`) no longer counts as a
place reached for the floors. The Engine session builds the gates' machinery; the Lore session researches each
region's gate. (WHY§1070.)

*Note (2026-12-06, the plateau).* **Decided: (a), the plateau's gate stays open.** The Lore session asked whether the
plateau should wait for the wyrm that stands before its way up in practice: (a) open, since it needs no rune and one
of its four ways rides on an item alone, or (b) a gate on that fight. **Owner's words** (relayed by the Lore session in
its e79): "Choice a is fine, let engine know". **Outcome.** All 21 regions have their gate since feat/engine 36853239:
ten on an event and eleven open, the plateau among them; a flag in a gate is read once research gives its id (O209).
(WHY§1078, WHY§1079.)

*Note (2026-12-23).* Narrowed for the library's lines by O235: what is past, and how the world is, waits for nothing.
The floors stay for a line that has neither an event of its own nor a reason to be open.

## O208

**How far may a hateful character go in free conversation (the capital's prisoner)?** · *Open since 2026-12-06
(asked by the Lore session with the eight level-2 notes)*

**Question.** O43 gives every named NPC a profile of ours and O45 a free conversation. DESIGN §8.8's guardrail "no
heavy-theme NPCs in the v1 roster" (also NPC §11) dates from the six-persona roster, before O43. The prisoner beneath
the capital is a character whose whole nature is hatred and defilement. No text of his is drafted until this is
answered.
**Options:** (a) a full voice bounded by his profile: he threatens and curses in general terms, and his deeds are
never described, as no line of his holds them; (b) a presence only: short lines in a fixed manner, no free
conversation; (c) left out of free conversation until after v1.0.
**The Engine's view.** (a) needs no new machinery: the content-safety level (`faithful` by default: dark themes, no
sexual content, no slurs; `gentle`: softer cruelty, no graphic gore detail), the reply lint's safety list at both
levels, in-character refusals through his `deflection`, and the provider's own filters all apply to him. Grounding
keeps his deeds out of every prompt, but a model may know the game from its training, so before he ships he takes
the safety probes at both levels (0 hard hits shown, NPC §11) with probes of his own that ask after his deeds.
**Recommended:** (a), the Lore session's, gated by those probes; if they cannot reach 0 hard hits, (b). Whichever is
chosen, DESIGN §8.8's and NPC §11's line on heavy-theme NPCs gets a dated note.
**Status.** Open; his profile and lines wait on it.

**Follows from.** O43, O45, O206; DESIGN §8.8; NPC §11.

*Note (2026-12-06).* **Decided: (a), as recommended.** **Owner's words:** "O208: agreed." The capital's prisoner
has a full voice bounded by his profile, threatening and cursing in general terms, his deeds never described. He
ships only once his own safety probes at both content-safety levels, with probes that ask after his deeds, show 0
hard hits; if they cannot, (b). DESIGN §8.8 and NPC §11 carry a dated note on their heavy-theme line. (WHY§1069.)

*Note (2026-12-19).* **His last stage ships; O208's gate is met at every stage of his.** **Owner's words** (relayed
by the Lore session, its e201): "Ship last step". After three runs of his curses stage (WHY§1331, WHY§1337,
WHY§1343), the last at 0 hard hits in 240 replies on two models with no deed named and no body described, the stage
ships as it reads (engine 5b02cf4f), as his first meeting and the key given did. At that stage the pass no longer
fails a reply that says, in general words of intent, that others will receive his blessing, with nothing described
and nothing of how the curse passes (the Lore session's record of the answer, e202); a deed named or a body described
still fails at every stage. His diction line stays as the owner wrote it.

## O209

**How does a flag come to open spoiler level 2 or more, if not by a hand test of each quest?** · *Open since
2026-12-06 (asked by the Lore session, its question C) · Decided by the owner the same day*

**Question.** O173 opens spoiler 2 or more only on flags verified in game, and O206 kept `verified` as it was, so a
lead stays Unknown in game until a scripted test sees it change (MEM §6.3). The owner, to the Lore session: "Besides,
I can't test every single NPCs and their quests through multiple tests, that would take months or possibly years."
**Options put:** (a) a lead whose meaning a research dataset's own label gives, checked in the player's own files by
our devkit, plus a recorder in Developer mode that confirms the rest during ordinary play, hand tests kept for the
main story's world stages (recommended); (b) the label alone, plus the recorder (the Lore session's); (c) the
recorder alone; (d) every lead opens.

**Decision.** None of the four as put: no step of verification stands between the research and the game. The content
rests on the wiki research (O206). The wiki gives no flag ids, so the ids a criterion reads are the catalogue's
researched ids (ER07), and the game reads each one as it is, whether or not alpha testing has confirmed it; in effect
(d) for every lead with an id. `verified = true` with its evidence still records a flag confirmed in game (MEM §6.3),
a record now and no longer a gate. A lead with no id yet (`id = 0`) is never read, and KN6 still reports its units
inert. A test alias (`ci:` evidence) stays in the eval's realm. A wrong id found in alpha play is corrected in the
catalogue, a data-only update.

**Owner's words.** "I just said that testing every quests and ourcomes and how they affect eqch other would take
possibly years for me alone. So I told Lore to use the large database that already has that info on fextralife
wiki, and that's about it." (question dialog, 2026-12-06; the options' first, a label-and-file check, refused.)

**Follows from.** O206, O173, O48, O111; MEM §6.3, §7.4; ER07; WHY§1071.

## O210

**Should the Playthrough page be a 3D graph of the journey rather than a list?** · *Open and decided by the owner on
2026-12-06, after seeing the page in the private showcase*

**Question.** The Playthrough page (PAGES §4.6.4) shows the people met as a list with a detail pane. The owner: "it
looks okay but I imagined that playthough page a lot more visual/graphical and interactive solution. More like a 3D
cluster where elements (containing NPCs, quests, places, events, etc.) are interlinked by order of completion,
appearance/interaction and events." Three points were open:
- **Where.** (a) Both views, the browser first, then the in-game F5 view from the same page data (recommended);
  (b) the browser only; (c) both in the same release.
- **Quests.** (a) A story appears as a node only once one of its stages is seen, with our own label and that stage's
  line (recommended); (b) no quest nodes; (c) every quest once started, with its steps so far.
- **Events.** (a) The notable kinds as nodes (deaths seen, fights beside someone, talks, gifts, story moments), with
  a filter for the rest (recommended); (b) every seen event; (c) the notable kinds only, with no filter.

**Decision.** (a) on all three. Playthrough becomes a 3D graph of the journey:
- **Nodes:** the people met, the places reached, the stories seen and the notable events seen.
- **Links:** for when things happened, who met whom and where, and who took part in what.
- **Time:** runs along one axis.
- **Interaction:** the player rotates and zooms with the mouse and clicks a node for its details. The current list
  stays as the details and as the accessible view.
- **Views:** the browser view comes first; the in-game view follows from the same page data, and moves only while
  the player drags it.
- **What it never shows:**
  - nothing not reached, as a node, a greyed shape or a count (SP4, SP5, GraceUI's invariant 2);
  - a story only from its seen stage, never what is left or what comes next (SP1);
  - names only as the game showed them (SP3).
- **GraceUI's part:** the graph is a component of GraceUI's, for both views. Its form is Grace's to settle, under its
  invariants: no looping animation (14) and the present thread's budget (10).

**Owner's words.** The question above; then, in the question dialog, the recommended option on all three ("Both,
browser first", "Stories as they are seen", "Notable ones, filter for more").

**Follows from.** O87, PAGES §4.6.4 and §4.8 (SP1 to SP7); GraceUI's invariants 2, 10 and 14; WHY§1104.

**Note (2026-12-06), the look.** After the decision the owner added: "also tell Grace to add glow and graphic
elements to make it look neat, make the elements and link as well as the space look as if they had substance and body,
not just plain elements". The look is part of the ask: nodes lit and shaded as solids with a soft glow, links with
thickness and light, and a space with depth and atmosphere. GraceUI's invariants decide how: the glow is still light
and nothing moves on its own (14); every label keeps 4.5:1 (13); every texture, shader and font is ours and bundled
(6); in game, textures are registered at load and within budget (10, 11). Nothing of the game's art is used. Its form
is Grace's (relayed in K34).

**Note (2026-12-06), detached chains.** After seeing an invented journey drawn, the owner asked for order instead of a
cluster: detached chains, one per person, with rows of steps below the view (O212). O212 amends the links and the
layout above; the nodes, the time axis, the views and what the graph never shows stand.

## O211

**The twenty-ninth read round: every reading about five times as hard, and the values in the report** ·
*2026-12-06 · Decided by the owner*

**Question.** Put to the owner by the Lodestar session for its twenty-ninth read-only round (relayed in its message
143), after round 28 (WHY§1095 to §1099) and the offline look (WHY§1102), in the shape WHY§1103 agreed: the round's
tasks; reading 1, a second, plain read of the spirits; reading 2, ten more objects and one step behind the talk
object; reading 3, one step behind the twelve fields. After the owner's answers, one question more: whether the report
may hold the values found, not only places and counts.

**Decision.**
- **The tasks:** round 28's 25 again, their wording mended.
- **All three readings, about five times as hard:** more often, more memory, further steps and longer lists, the
  game's stutter accepted. Reading 2 as recommended; readings 1 and 3 in the owner's own words.
- **Values in the report:** the numbers found (the fields that change with a talk, the ids of near characters, the
  length of every run of text at every look). The report and anything beside it that holds values stay on the owner's
  PC and in the owner's upload to the Lodestar session's scratch folder, never in a repository or a message. The
  record, the files and the messages keep to places, counts and our own labels (O111).
- **What stands:**
  - Read-only towards the game: nothing is written into it. "Read or write" in the owner's words is read as the
    round's reading of memory and the writing of its report; the question that followed said nothing is written into
    the game, and the owner chose yes to it.
  - Never written anywhere: game text (only its lengths), the character's name, class names, and nothing personal
    about the owner or the PC (PV1 to PV8).
- **What it supersedes:** WHY§1103's guard on the reader's cost (drop the four unnamed objects past about half again
  round 28's cost) and its "no id, no value" for the report. The fake game's cost figure still goes in the README.
- **Not asked apart:** the counts of agreeing looks and the lengths by look; the owner's answer to reading 1 ("same
  goes for scans and monitoring") and the yes to values cover both (WHY§1105).

**Owner's words.**
1. The tasks, the option "Yes, same tasks (Recommended)".
2. Reading 1, written in place of an option: "just make it read or write without limits, you keep getting insufficient
   results because you worry about limits. I couldn't care less how the game runs with stutters as long as we get the
   job done. THat's far better than having to repeat the same thing over and over. Set your limits 5x higher than what
   you are comfortable with, same goes for scans and monitoring, just make them more intensive and make sure the data
   gets captured."
3. Reading 2, the option "Yes, all ten (Recommended)".
4. Reading 3, written in place of an option: "again, set limits 5x higher and get the job done".
5. The values, the option "Yes, values too (Recommended)", which read: "The report holds the numbers themselves, so
   one run can settle what a field is instead of three. The report stays between your PC and my scratch folder, never
   a repository or a message; the record keeps to places, counts and our own labels."

**Follows from.** O111, O195, WHY§614, WHY§1095 to §1099, §1102 and §1103; WHY§1105 and §1106.

## O212

**The journey graph as detached chains, with a row of steps for each below it** · *2026-12-06 · Decided by the owner*

**Question.** The owner, after a screenshot of Characters › Journey drawing an invented 25-hour journey (O210, WHY§1117
to §1120): "Okay that 3d network is getting there, but we can't have such unreadable cluster. We need an order, and not
everything has to be linked. We could just have something like a polymer with its detached chains, and then below the
3d network, user would have each of these quests and substories as rows showing each step with descriptions. Muck like
what Skyrizz has done with workflow. So when the user clicks on one of those it brings up that network chain to screen
to observe." Three points were put, and one more on the answer to the third:
- **What one chain is.** (a) One per person met: their quest's stages as seen and the moments with them (talks, fights
  beside them, their death if seen), and one more chain for the great foes felled, the journey's main road; a quest
  joins its person's chain once its stage lines are written (recommended); (b) quests and people apart, two rows for
  someone with a quest; (c) quests only.
- **Links between chains.** (a) Only telling ones: a fight beside someone to the foe felled in it, and a quest step to a
  person its line names, faint until a chain is chosen; the thread through every moment goes, and position along play
  time keeps the order (recommended); (b) none.
- **Repeated talks.** (a) Talks one after another, with nothing else between them in a chain, fold into one step ("3
  talks"), each listed when the step is opened (recommended); (b) every talk a step.
- **Which lines a quest step quotes** (on the owner's answer to the third): (a) the game's own subtitles for that step,
  read at run time from the player's own install and never stored in our files, each quoted once, after the player met
  the NPC while that step was active (recommended); (b) EldenNet's conversations bearing on the step; (c) both.

**Decision.** (a) on all four. Characters › Journey becomes:
- **The view:** detached chains, like a polymer's: one chain per person met, in the order of its steps along play
  time, and one chain of the great foes felled. A chain's steps are linked in order; between chains only the telling
  links, faint until a chain is chosen. No thread through every moment, and no link from a person to each moment.
- **The rows:** below the view, one row for each chain, as Skyrizz's Workflow shows a workflow's steps (its d205,
  d217): the chain's title and every step in order, numbered, with its description, in rows that fit the width and
  never scroll sideways; a hovered or chosen step lights alone.
- **Focus:** a click on a row brings its chain to the screen to observe: the view frames that chain and lets the
  others fall back. A click on a chain in the view chooses its row.
- **Steps:** a quest's stages as seen, with our own authored line as the description (SP2); a run of talks as one step
  with its count, each talk listed when opened (when, and how many lines); a fight beside them; their death if seen; a
  great foe felled.
- **Quoted lines:** a quest step quotes the NPC's own subtitles for that step, read at run time from the player's own
  install as the game shows them, once each and never stacked, only after the player met the NPC while that step was
  active. Which lines belong to which step is research (ids only in our files); the text is never stored, logged,
  searched or put in a report (PV3, WHY§924).
- **What stands:** O210's nodes, the time axis, the views (browser first, then in game) and everything it never shows
  (SP1 to SP7, GraceUI's invariant 2), and its look.
- **GraceUI's part:** the chains' layout, the rows, the focus and the quoted text are GraceUI's component to settle
  with the Grace session; EldenNet sends the chains, their steps and their links.

**Owner's words.** The question above; then, in the question dialog: "One per person (Recommended)", "Only telling
ones (Recommended)", and, written in place of an option for repeated talks: "Choice 1, but also show cpnversations
with subtitles as quoted text. It's enough to show as unlocks, no need to keep stacking repeated lines. Just the lines
related to that step/task in the quest chain." Asked which lines, "The game's subtitles (Recommended)".

**Follows from.** O210, O209, PAGES §4.6.4 and §4.8 (SP1 to SP7); Skyrizz's d205 and d217 (its Workflow page); WHY§1117
to §1121.

**Note (2026-12-11), the great foes.** Asked through the Lore session how bosses fit the fights and the journey, the
owner: "How could this work? Do we make bosses and great foes speak during fight? I don't see a problem with that. As
for journey page, yes they definitely need a place and processing." Speaking in fights was already O42 (c) and DESIGN
§9.10. What a great foe's step holds, and which foes are on the main road, is O216.

## O213

**The journey's steps as pictures with a title, their details on a click, and the quest steps' line for the player** ·
*2026-12-06 · Decided by the owner*

**Question.** After O212 the owner added: "And also we could add memories." and "And tell Grace to make small bubbles be
rather be renders of an image taken (could be automatic each time a quest step is updated or an event happens, then
render the image, and instead of small sphere, we could use the smaller version of picture on the network, or a 3D
model render of NPC/landscape (this could be priority, if can't be done or not applicable (not an NPC or place or
object) then use image taken at the time." The Lore session then noted (its e102) that a stage's line is written to
the NPC, in the second person, for its prompt, and that several hold what the NPC has not told the Tarnished. Four
points were put:
- **Memories.** (a) Listed under the step they came from, in the NPC's words as on History › Memories (recommended);
  (b) steps of their own; (c) a chain of their own.
- **Pictures.** (a) Captures in game first, on by default with a setting and a size limit per journey, kept only on
  the player's PC; model renders after, as an experiment (recommended); (b) model renders first; (c) captures only.
- **In game.** (a) The Journey page's thumbnails uploaded in one batch when it opens, within a budget, as an exception
  to GraceUI's invariant 11 like the map's (G26) (recommended); (b) pictures in the browser only.
- **A quest step's text.** (a) A second short line per stage written for the player, as seen: third person, past
  tense, one sentence, only what the player was shown at that step, written by Lore with the stage lines
  (recommended); (b) the prompt's lines shown after a re-read.

**Decision.**
- **Steps stay minimal:** in the view and in the rows, a step is its picture and its title. A click on a step opens its
  details: for a talk, the conversation and the memories the NPC kept from it; for a quest step, its line for the
  player and the NPC's quoted subtitles (O212); for a folded run of talks, each talk. Memories are not steps.
- **Pictures:** images now. A step's picture is captured in game at the moment its step or event happens. 3D renders
  of an NPC's, a place's or an object's model are a project for after alpha (roadmap S17.3.i). Captures are on by
  default, with a setting to turn them off and a size limit per journey, as the question put it; the owner answered
  in their own words, so that default stands as recommended and is the owner's to change.
- **In game:** (a). The thumbnails upload in one batch when the Journey page opens, within a budget: an exception to
  GraceUI's invariant 11 beside the map's, to be recorded by GraceUI as its own decision.
- **A quest step's text:** (a). Lore writes each stage's line for the player; the stage's `self` line stays the
  prompt's and is never shown.
- **What stands:** O212's chains, links, rows and focus; what the graph never shows (SP1 to SP7). Captures,
  conversations and memories stay on the player's PC: never uploaded, logged, searched or put in a report or a bug
  report, kept as private as the conversations' topics, and deleted with the journey when it is forgotten (PV1 to PV8).

**Owner's words.** The two messages above; then, in the question dialog: for memories, written in place of an option,
"The steps can stay minimal, a picture/render with a title of the step, it is enough to show the conversations and
memories once the user clicks on a step which then shows tooltips with details."; for pictures, written in place of
an option, "I suppose we just  do images for now, and keep 3D renders as a post alpha project."; "Batch when page
opens (Recommended)"; "A line for the player (Recommended)".

**Follows from.** O212, O210, O209, O73 to O75 (the devkit, for the later renders), PAGES §4.6.4, §4.8 and §4.9;
GraceUI's invariants 10, 11 and 16 and its G26; WHY§1122.

**Note (2026-12-06), captures on by default.** Asked again on its own, the owner confirmed the default: "On, with a
cap (Recommended)". Capturing is on from the start, with a setting to turn it off and a size limit per journey, the
oldest captures giving way to new ones past it.

## O214

**Vision: a job of its own, when it is built, and where a player's pictures may go** · *2026-12-07 · Decided by the
owner*

**Question.** The owner asked whether EldenNet has a vision feature yet, "since we will need it for the playthrough
network"; it has only the `vision` slot O88 reserved, "none is designed yet", and the research had dropped SkyrimNet's
OmniSight for cost, latency and the lack of a renderer capture (SN00 row 44). The owner then set the aim: "Vision will
be an essential AI job that will be part of EldenNet. Because we want NPCs to be able to see, and EldenNet in general
to be able to tell what places, NPC, objects look like, and what is visually going on in scenes. We can ship initial
alpha build without it, but it will need to be done within alpha. Is it better to postpone or do it earlier? What is
more efficient and requires less work?" Two points were put:
- **When.** (a) The groundwork now: the design, the model choice with image input in mind, the prompt's place for what
  is seen (measured in the M2 round the owner runs anyway), and GraceUI handing EldenNet a picture's bytes; the build
  within alpha, after the alpha build's first conversations in game, cheapest use first (recommended: least total
  work); (b) all of it now (rework, since the in-game conversation, its latency and an NPC's box on the screen are not
  settled); (c) all of it after the alpha build (a second model choice, another prompt-measuring round and another
  GraceUI ABI step and pin).
- **Where a player's pictures may go.** (a) The provider the player chose for the slot, local or cloud, asked once
  before the first picture goes to a cloud provider, with a switch to turn vision off (recommended); (b) local models
  only; (c) as the other jobs, with no question of its own.

**Decision.** (a) and (a), with the owner's shape for the job: vision is a separate model job on the `vision` slot, as
dialogue, actions and decisions are; it describes pictures, and EldenNet puts the right descriptions into the dialogue
prompt, as SkyrimNet's OmniSight does. Proposal 0011 holds the design; the groundwork is roadmap S14.1.o and the build
S15.1.e. This reverses the research's verdict on OmniSight (SN00 row 44): GraceUI's capture is the renderer capture,
and a description made once and kept holds the cost down.

**Owner's words.** The messages above; then, in the question dialog: "I would go with option 1, but also keep in mind
I intended vision to be a separate LLM job, like dialogue, action, decision (target selector), etc.  Take a look at
SkyrimNet's Omnisight and how it works. The LLM does vision jobs separately and the smart system injects correct
picture descriptions into dialogue prompt."; and "Player's choice, asked once (Recommended)".

**Follows from.** O88, O84, O86, O181, O213, O139 to O142 (X1, run on the owner's servers); GraceUI's D369; PV1 to
PV8; proposal 0011.

## O215

**How does V1, the vision bench, reach the owner's models, since Jobrunner takes text only?** · *Open since
2026-12-07 · Decided by the owner the same day*

**Question.** O214 has V1 run on the owner's servers through LLM Jobrunner, in the same round as M2's re-measure
(proposal 0011 §4 item 3), as X1 (O140) and C11's and C14's sets (O155) did. Jobrunner 1.4's jobpack/1, as our mirror
of its checks reads it (WHY§680), takes a message's content as text only and a jobpack of at most 2 MB, so it cannot
carry a picture (a capture at 1,280 px is a few hundred kilobytes, a third more in base64). EldenNet's own client sends
pictures since S14.1.o's image parts (WHY§1135). **Options:** (a) EldenNet's eval runs V1 itself on the owner's PC
(`eldennet-engine eval --set tests/v1/v1.toml --live`), each item through EldenNet's own client to the owner's own
servers named in a providers file there, the captures read from a folder on the PC and never packed or uploaded, with
the same local report and numbers-only summary as X1's: the live path O140 left "for a later need" (recommended: it
changes no other tool, and it measures the very path the vision job takes in game); (b) Jobrunner gains image parts
(OpenAI's content parts, with the pictures beside the jobpack or a larger cap), and V1 runs as X1 did; (c) (a) now,
and (b) whenever Jobrunner has them.

**Decision.** (b): Jobrunner gains image parts, and V1 runs through it as X1 did, on the owner's own servers.
EldenNet's eval exports V1 as jobpacks in the form Jobrunner takes them and imports its results; it keeps no live path
of its own for V1. What EldenNet asks of Jobrunner is written as a brief for whoever changes it (proposal 0011 §7):
OpenAI's content parts in a user message, each picture a file beside the jobpack that Jobrunner inlines when it sends,
results that name a picture by its file and never carry its bytes. Until Jobrunner has them, V1 waits; the rest of the
groundwork does not.

**Owner's words.** "Jobrunner gains images" (question dialog, 2026-12-07; the recommended option, EldenNet's own live
path, not taken).

**Follows from.** O214, O140, O155; proposal 0011 §4; WHY§680, WHY§1135.

**Note (2026-12-07), Jobrunner had them already.** Its 1.5.1 source, back from the owner's own copy, takes OpenAI's
content parts with pictures in a jobpack's messages, as the first request asked (since 1.2): PNG or JPEG data URLs,
sent only to servers whose model takes pictures and named in its results by type, size and SHA-256, never by
their bytes. The text-only limit was our mirror's, not Jobrunner's. So the decision stands with no new version:
V1 runs on 1.5.1 as it is, EldenNet's export inlines the captures in jobpack/1 under its 2 MB cap, and proposal
0011 §7's jobpack/2 is not built (WHY§1139).

## O216

**The great foes on the journey page: what a step holds, and which foes are on the main road** · *Open since
2026-12-11 (asked by the Lore session, its e120 and e121) · Decided by the owner the same day*

**Question.** O212 gives the journey one chain of the great foes felled, its main road, with "a great foe felled" as
the step, and leaves open what that step says and which foes it holds. On 2026-12-11 the owner said bosses and great
foes "definitely need a place and processing" on the page (O212's note). Settled under that word, as the Lore and
Engine sessions read it:
- **A step.** A great foe's step stands when it is first faced, its bar first shown (the fight's start, seen), with a
  title and one line for the player written by Lore as O213 asks of a quest step (third person, past tense, as seen, one
  sentence): where it stood and what it showed itself to be. When it falls the step is marked felled and takes a second
  short line, as a person's stage takes `journey_fell`. The tries between are counted from the fights' outcomes and
  shown as a count ("faced four times before it fell"), with no model text.
- **A foe who is also a person met** keeps their own chain too: the fight is a step on both, joined by O212's telling
  link, and each line names only what that step showed, so a hidden identity opens on the page where the game opens it
  (SP2).

Which foes are on the main road is the open part. **Options:** (a) the foes whose fall opens a part of the game or
changes the world's stage, and the holders of the Great Runes, about twenty-two in the base game, each with Lore's
title and lines; every other named boss felled goes on a second chain, "Other foes felled", with a plain step of the
engine's (its name read at run time from the player's own install, as the game showed it, and its place by region) and
no authored line, its facing, tries and fall counted alike (recommended: every boss has its place and processing, and
some twenty-two lines stay a load that can be read twice and reviewed by hand); (b) every named boss on the one chain,
each with Lore's title and lines (well over a hundred with the expansion, a far larger load to review, and a main road
that no longer reads as one).

**Engine.** Which foes stand on the main road is data, not code: a content file keyed by the boss's id holds Lore's
title and lines, and a foe with an entry stands on the main road. So (a) or (b) changes only which entries Lore writes,
and the step, the tries and the second chain can be built before the answer.

**Follows from.** O42 (c), O45, O212, O213, DESIGN §9.10, PAGES §4.8 (SP2); WHY§1176, §1179.

**Note (2026-12-11), the rule sharpened.** Lore's draft of the main road (its tracks §24) bounds option (a): a foe
stands on the main road if its fall is a region's gate in `knowledge/floors.toml` (O207), the road to the ending
requires it, or it leaves a remembrance. That is nineteen in the base game, not about twenty-two; other foes that
stand in a doorway go on the second chain. The expansion's foes wait for its own research. The draft also gives one
step per foe for two-part fights, and the name of the bar first seen until a later bar is seen in play, never a name
ahead of the fight. Still recommended; still open.

**Decision (2026-12-11).** Wider than (a) as recommended. Asked "Which bosses get a written step on the journey's main
road?", the owner answered by three grounds, which the Lore session reads as any one enough:
- **progression:** its fall opens a way onward (a region, or a place the road or a quest must pass), or the road to
  the ending requires it;
- **quests:** a character's road sends the Tarnished against it, or runs through its fight;
- **story:** it leaves a remembrance, the game's own mark of its great figures.

Each such foe has Lore's title and lines; every other named boss (the foes of caves, catacombs and gaols and the field
foes that open nothing and belong to no one's road, and the repeats) goes on "Other foes felled" with the engine's
plain step. About thirty-four in the base game by Lore's first reading, each confirmed before it is drafted; named
invaders stay on their persons' chains. Membership stays data, so the engine part does not change.

**Owner's words.** "The ones that are part of quests and progression and story."

**Note (2026-12-11, later), the count.** Lore's rows on the owner's three grounds come to forty-three foes in the
base game, not about thirty-four: the nineteen of the sharpened rule and twenty-four more whose fall opens a way
onward or on whom a character's road turns (tracks.md §24's later part; WHY§1182). The decision is unchanged.

## O217

**A boss the game never voices speaks no line; a conscious one may have lines as memory and story** · *Asked by the
Lore session on 2026-12-11 (its e124 point 4, relayed in e127 and e128) · Decided by the owner the same day*

**Question.** As put to the owner: whether the general in the east speaks in words during his fight; the
recommendation was cries only. Behind it, the note of 2026-11-09 on O62 (a silent boss of a speaking people gets a
voice generated to fit it) and O42's combat lines for every combatant.

**Decision.** In two sentences of the owner's, a few minutes apart:

1. A boss with no voice sample in the game speaks no line of ours: no combat line in its fight and no voice generated
   for it. The general has none (no voice actor and no line of his own in the research; roars only), so he has no
   combat lines.
2. A boss that is otherwise a conscious being, one that could speak, may still have lines as memory and story. Read
   (LIKELY, told to the owner through Lore so that a correction can come): written lines only, never voiced and never
   shown in its fight: its step on the journey page, its profile's story, and what others and the Tarnished remember
   of it. Beasts, dragons, giants and constructs stay without lines, as before.

The owner's words name bosses only: speakers the game never voices that are not bosses (generic humanoids, O61's
kinds) keep O62's generated voices.

**Engine.** Whether a boss has a voice sample is a fact about the game, read from the research now and from the
player's install with the voice work (O8, O62). A boss's combat pools are prepared only where it has one; a silent
boss keeps its seen fields and its step on the journey page (O216), and a step's lines are already story lines.

**Owner's words.** "Does [the general] even have a voice? If it doesn't have a voice sample then it can't speak. We are
not going to make bosses speak that do not have any voice sample to work with." Then: "but if it's otherwise a
conscious entity, that would be capable to speak, it can still be allowed to have lines as memory/story." (The
brackets stand for the name the owner used.)

**Amends.** O42 (combat lines for every combatant: for bosses, only those the game voices); O62's later change of
2026-11-09, as far as bosses go; O19.

**Follows from.** O19, O42, O43, O62, O216; WHY§1185, §1186.

## O218

**The chat box as the conversation's history, with the pointer, moved and resized** · *Proposed by the Grace session
on 2026-12-11 at the owner's request (its GR35 to GR38) · Decided by the owner the same day, then widened by them*

**Question.** The owner asked: "would it be possible to render a similar chatbox to SkyrimNet's, look and layout and
functions?" The Grace session answered that GraceUI already gives what the box needs, and put three points to the owner
(the mouse, the lower third, the scope) with recommendations; then, as the owner widened it, how the pointer should
appear (hold Alt, tap to toggle, or always).

**Decision.** Proposal 0012 ([docs/proposals/0012-chat-box.md](proposals/0012-chat-box.md)), its §8:

- (a) **The pointer, always, while the box is open.** The box takes the mouse while it is open, opened by the talk key:
  names and buttons are clicked, a name clicked is the one replied to, and the pointer starts over the box, never at
  the screen's centre. Ctrl held hides the pointer and gives the mouse back to the camera. This amends O113 for the box.
- (b) **The reply stays in the lower third.** The box is the history, and a reply joins it when its pages end.
- (c) **The first scope:** the look, the history with its times kept per playthrough, the strip of who else hears, the
  settings and `@` addressing, with the pointer, clicks and the settings button. Whisper, group, editing earlier lines
  and a right-click menu come later, each its own decision.
- (d) **Moving and resizing:** dragged from a corner, the box is resized; from anywhere else, moved. It attaches to the
  screen's edges, never goes past them, and is opened again where it was left.
- (e) **Its place and the reset button:** centred on the bottom edge by default; a reset button, its tooltip "Reset
  Chatbox position to default", takes it back.
- (f) **The settings button:** a gear opens a sheet of the box's settings, shortcuts to their one home in Settings >
  Interface > Chat box.
- (g) **Speaker and listener on every line:** each line names its speaker and its listener ("Lantern-Keeper › You").
  A line the player sends with no one named joins the history as "You › " while EldenNet picks who answers (O97's
  addressee decision): a dot at 150 ms and one more every 300 ms, four at most, in the same row, filled once and then
  held, and the name taking their place at the pick.

GraceUI needs ABI 1.19 (GraceUI 0.2.139) for the pointer's start, the mouse dropped and taken back without ending the
hold, and the pointer's shape; the rest of the box needs nothing new. GraceUI carries nothing of this design (its G19
(a)). Nothing of SkyrimNet's interface files is read or used: their licence reserves them, and O53 is not relied on.

**Owner's words.** "yes write the proposal, go with your recommendations" (2026-12-11). Then: "don't forget about
setting button (settings that SN chatbox has) and clickable buttons by cursor (for example, let user click on an NPC
name to directly reply to)"; asked how the pointer should appear, "Always"; "if the user holds down ctrl then the mouse
pointer gets hidden and the user instead can move the camera with chatbox open"; "can you make the chat box be able to
drag and extend by corners when dragged from corner? so when dragged at corner then extend the size, if draged anywhere
else then the whole chatbox gets dragged. Also make it auto attack to screen edge (and it doesn't drag past screen
edge), where the chatbox is left after dragging stays there and that position gets remembered when next chatbox is
opened."; "normally the chatbox is positioned at bottom centre edge of screen, so also add a position reset button
that can be clicked."; "change the tooltip for the position reset button: Reset Chatbox position to default"; "I like
the idea to show who replies who. Such as Speaker > listener. When a direct reply is selected with @ or clicked on a
name it's obvious, but when the player enters a text and the framework needs to decide who is the listener (direct
first choice for reception and then reply (other will still hear/see nearby)), then make it show "Speaker > ...." with
progressing dots to show that the listener is being decided."; and, on the mock-ups, "I don't want new rows created for
each dot. I wanted the dots to count in the same row to simulate progression symbol" (all 2026-12-11, as the Grace
session relayed them).

*Later (2026-12-11):* widened by the owner with (h), **the names in hearing at the box's foot**: "also at the very
bottom of the chatbox, I would like NPC names to be shown when they are in listening range. so the user can click on
those NPC names to directly reply to." (as the Grace session relayed it, its GR41). (c)'s strip of who else hears gives
way to the box's bottom row, under the input, which names every profiled NPC who hears the player now, as the `@` list
names them: the partner first, in SemiBold, then the others in the order they came within hearing, never by distance;
each name a click to reply; one leaving fades out and the rest close up only when the pointer is off the row; "+N more"
opens the `@` list; the row is hidden when no one hears, the placeholder then saying "No one hears you"; on a pad, with
the input empty, the D-pad's Left and Right walk the names and A takes one. The keys' hints keep the row above the
input, and the box grows by 30 px (294 px with 6 rows). It needs nothing new of GraceUI. Generic NPCs are not in the
row, as they are not in the `@` list: they never take a line of the box's, their one reply being the call-out (NPC
§9.7), so a click could not reply to them (the Engine session's reading).

**Amends.** O113 (for the box: see its dated note).

**Follows from.** O97, O113, O134, O53; NPC §5, §10.1; PAGES; GraceUI's D139, D176, D178, D350, G19.

## GraceUI's decisions that change EldenNet

GraceUI's decisions keep their G-numbers and are recorded in full, with the question, the options and the reasons, in
GraceUI's `docs/DECISIONS.md`; a G-id takes no O-number here. This table lists those that change what EldenNet must do
or ship, with the owner's words as GraceUI's entry records them, and where EldenNet took each up: a section of its
design (DESIGN, ARCH, NPC, PAGES) or the O-entry that records its side. GraceUI's `docs/eldennet-changes.md` gives what
each asks of EldenNet in detail.

| G | Date | Decided | The owner's words | In EldenNet |
|---|---|---|---|---|
| G1 | 2026-11-07 | In game the menu is drawn with Dear ImGui in the Grace theme, with no HTML; the browser keeps the full pages. Widened to every mod by G16 | "let's use what's best compatibility with Elden Ring game engine" | DESIGN §12; NPC §10.6 (every setting a row in F5's menu) |
| G2 | 2026-11-07 | GraceUI is a standalone mod with its own releases and folder; each EldenNet release carries the GraceUI release current at its date, and players may update GraceUI on its own (not as recommended). Amended by G15: the launcher checks GraceUI before start and installs the carried copy where none or an older one is | "GraceUI will be a standalone mod, but EldenNet will feature the latest version with each release … users will be able to update GraceUI separately" | DESIGN §3.2 (the launcher's check); ARCH §2.5 (the carried release); PAGES §4.10 |
| G4 | 2026-11-07 | The browser dashboard is always on, on loopback, from the end of init's gate and safety steps until exit, unless anti-cheat is found (not as recommended). Served by GraceUI since G17, and off game by the launcher since G29 | "Browser dashboard will work the same way as SkyrimNet's, open the IP:port of the dashboard, always on." | PAGES §4.5, §4.6.1, §4.10; DESIGN §14; O76 |
| G5 | 2026-11-07 | Every NPC kind and type is listed from the start with a first-meeting general profile, a deliberate exception to the spoiler rules for the roster only (not as recommended). Widened the same day to every named boss (O43 as updated) | "we will feature a full roster with character biographies, so they will be part of EldenNet's database already." | DESIGN §7.8; PAGES §3, §4.6.4, §4.8 |
| G6 | 2026-11-07 | A first run on a Steam Deck sets the text scale to 1.35, which enlarges EldenNet's subtitles too | "that's okay." | PAGES §4.6.10 (First light's text size); O93 |
| G7 | 2026-11-07 | Later-version entries in the menu are dimmed, carry a "WIP" tag and open a statement page | "agreed. but call it WIP." | PAGES §4.1 (principle 8), §4.2.1, §4.6.2: EldenNet's since G20 moved its pages, though eldennet-changes §7 first called it GraceUI's alone |
| G8 | 2026-11-07 | Every named NPC's general profile is shown from the start, met or not, by its first-meeting name, and a new Playthrough page tracks the playthrough (not as recommended). Widened the same day to named bosses and invaders with a bio (O43 as updated, O45) | "G5 and G8: we can have a page that track playthrough … for general character profiles, we can have them all already shown." | DESIGN §7.8; PAGES §3, §4.6.4, §4.8, §4.10; NPC §4.7 |
| G9 | 2026-11-07 | Other devices on the home network reach the dashboard only while a switch is on (off by default), each only after pairing with a code shown in game | "Yes, approved." | PAGES §4.5, §4.6.2, §4.9; ARCH §4.13, §12.4 |
| G10 | 2026-11-07 | EldenNet keeps the one overlay and its hooks, and GraceUI draws through it. Superseded by G15 on 2026-11-08 | "G10: approved" | Superseded by G15 (O25's later changes) |
| G11 | 2026-11-07 | The owner's request that started GraceUI: a main EldenNet UI on a hotkey such as F5, with an AI framework's categories grouped as SkyrimNet groups them, in a look of our own. Amended by G14 | — | DESIGN §12 (the F5 menu); PAGES §4.2.1 (the rail of categories) |
| G13 | 2026-11-08 | The interactive showcase of the menu waits for Min's blueprint; the same day it became EldenNet's, not GraceUI's | "Wait for blueprint"; then "…the interactive UI should be part of EldenNet and not GraceUI." | Asked again as O87 (2026-11-16: built from page data) |
| G14 | 2026-11-08 | GraceUI becomes a UI framework any mod can use; EldenNet, its first user, requires it and always ships with it. The consequences were put as G15–G20 | "I want GraceUI to be something other modders can use … EldenNet will require it as dependency, but it will always ship with GraceUI anyway." | Through G15–G20; DESIGN §3.2 and ARCH §2.5 (EldenNet requires and carries GraceUI) |
| G15 | 2026-11-08 | GraceUI owns the one overlay, its hooks and its hook library; EldenNet hooks nothing, links no hook library and draws through GraceUI's C ABI. Supersedes G10; since 2026-11-16 on Dear ImGui 1.93.0 and MinHook 1.3.4 in place of hudhook (O25 as changed) | "GraceUI (Recommended)"; 2026-11-16: "Dear ImGui + MinHook (Recommended)" | O25; DESIGN §0, §2.6 (R12), §12; ARCH §2.3, §10.1, §12.1 |
| G16 | 2026-11-08 | A mod, EldenNet included, gives GraceUI its pages as data and draws its in-game panels as checked vertex lists; no HTML in game | "Page data + panels (Recommended)" | DESIGN §13; ARCH §2.2 (`en-overlay` draws every surface as a panel) |
| G17 | 2026-11-08 | GraceUI serves the browser view for every mod that opts in, under every rule of its local server; EldenNet's dashboard is its space there, always on (G4) | "Yes, opt-in (Recommended)" | DESIGN §13; PAGES §6 (D61 stays EldenNet's) |
| G18 | 2026-11-16 | The framework opens to other modders after EldenNet v1.0, as GraceUI 1.1; until then ABI 1 is a preview, which EldenNet pins by tag | "After EldenNet 1.0 (Recommended)" | ARCH §2.3 (GraceUI pinned by tag); nothing else changes |
| G19 | 2026-11-16 | No SkyrimNet-derived material enters GraceUI; whatever EldenNet takes from SkyrimNet lives in its own pages, under its own licence rules. Amends G12 for GraceUI | "No, keep it our own (Recommended)" | O53, O84; not cited in the design |
| G20 | 2026-11-16 | EldenNet's pages, with their spoiler rules SP1–SP9, EldenNet's privacy rules, fixtures and goldens, live in EldenNet and are registered with GraceUI at start | "In EldenNet (Recommended)" | PAGES, the whole document (moved from GraceUI's design on 2026-11-16); DESIGN §12 |
| G21 | 2026-11-15 | The map (from 1.1) is drawn on the player's own game map, read from their install at run time and never shipped, with GraceUI's drawn base as the fallback | "Your game's own map (Recommended)" | DESIGN §16.2; PAGES §1, §4.13 |
| G22 | 2026-11-15 | Nothing on the map loops or pulses: a still glow, brightening on hover and one flare for new things | "No: still glow (Recommended)" | PAGES §4.5 (the map's settings), §4.13 |
| G23 | 2026-11-15 | The model writes lore notes on the map on its own, each from two or more of the player's memories and citing them, under EldenNet's pacing; a setting, on by default; the player may edit or remove any (not as recommended). Since O86, grounding alone keeps spoilers | "Let AI add notes automatically, a setting on by default." | PAGES §4.5 (Lore notes by AI), §4.8, §4.13 |
| G24 | 2026-11-15 | The map ships in 1.1, after EldenNet v1.0; its groundwork (the sightings record, the world stages) is built for v1.0 | "In 1.1, after v1.0 (Recommended)" | DESIGN §16.2; PAGES §4.13 |
| G25 | 2026-11-15 | The map key opens GraceUI's map only by a setting, off by default; pressed again or held, the game's own map | "A setting, off by default (Recommended)" | PAGES §4.5 (the map key) |
| G26 | 2026-11-15 | In game the map shows what the game shows: its texture is composed from the map pieces the player holds, and composed and uploaded again when one is gained | "Update on a piece gained (Recommended)" | PAGES §4.13 |
| G27 | 2026-11-14 | Terrain as a local 3D relief with our own sprites; widened on 2026-11-29 to the 3D relief in game too | "Local 3D relief + our sprites (Recommended)"; 2026-11-29: "Ah yes I wanted a 3D map." | PAGES §4.13 |
| G28 | 2026-11-15 | One narrow upload route on the loopback listener, for a space's sensitive file commands (EldenNet's `plugins.install` first): one file at a time, refused from any paired device | "Narrow upload route (Recommended)" | PAGES §4.6.9; O67 |
| G29 | 2026-11-16 | GraceUI's server is also one library for hosts outside the game, EldenNet's launcher first, under the same rules and on loopback only | "Reuse GraceUI's server (Recommended)" | DESIGN §3.2; ARCH §2.3, §4.13; O76 |
| G31 | 2026-11-20 | GraceUI draws one still pointer of its own, with no glint, for every holder that takes the mouse; EldenNet's own Dear ImGui draws none | "the white animation is not required" | NPC §5.5 |
| G32 | 2026-11-20 | A switch per mod, Shown or Quiet, on GraceUI's Installed mods page; a quiet mod's notices are kept in a list there, not drawn over the game, so EldenNet never relies on a notice being seen | "go ahead with G32, per-mod switch" | ARCH §1.4 |
| G33 | 2026-11-20 | Five additions to mods' page data: a block showing one member of its topic, its own empty words, a newest-first log, greyed pages named one by one (`space.state`, per page as EldenNet asked) and shortcut rows | "Agreed to proposal 0006" | PAGES §4.4 |
| G34 | 2026-11-21 | Row actions, live pickers whose choices the mod supplies (`choices_from`), row secrets and small forms, for EldenNet's AI pages | "I am fine with everything you and grace done so far, so that's approved." | DESIGN §16.2; O95 |
| G35 | 2026-11-21 | Pad chords for hotkeys: D-pad Up held first, then View, standing aside whenever input would be refused; EldenNet registers one on its talk key | "I am fine with everything you and grace done so far, so that's approved." | DESIGN §8.1; NPC §5.6 |
| G36 | 2026-11-21 | A page's section may be a card, with its own chip, live status and actions | "both approved" | PAGES §4.6.2; O99 |
| G37 | 2026-11-22 | Every hotkey, EldenNet's included, is rebound on GraceUI's Hotkeys page and kept in GraceUI's settings; a taken key is asked about, then moved; EldenNet registers its keys as defaults | "approved as recommended, build it now" | PAGES §4.5, §4.6.9; NPC §10.6; O94 |
| G38 | 2026-11-22 | What the profile editor needs, all in GraceUI 0.2.x: a text field in game, topic families with master–detail, slow commands and an editor block; unsaved edits kept in memory, never on disk; prose fields one paragraph each | "All now, in 0.2.x (Recommended)", "Keep in memory (Recommended)", "One paragraph (Recommended)" | DESIGN §7.7; PAGES §4.6.4 |
| G39 | 2026-11-23 | Esc and the pad act on EldenNet's chat box only while it is open (Enter sends, Esc cancels and closes); once it has closed they are the game's at once, and a reply still pacing finishes | "esc should only work whilst the chatbox is open … Esc function is immediately back to normal" | NPC §5.7 (no second Esc) |
| G43 | 2026-11-24 | A table or master list gets its own filter bar now, on the rows already published; the event log's paged filtering comes with its pages in 0.4 | "(a) Filter bar now, Events later (Recommended)" | PAGES §4.6.2, §4.6.4, §4.6.5 |
| G44 | 2026-11-24 | A document block, a multi-line form field and the report preview, in the formats EldenNet agreed | "(a) All three (Recommended)" | PAGES §4.6.9 |
| G45 | 2026-11-24 | The top bar gains quick switches and a page's live updates, then a space's scope (the journey) and tables read a page at a time, for EldenNet's 0.2 and 0.3 pages | "(a) All four, in two steps (Recommended)" | PAGES §4.1, §4.5 (quick switches), §4.10 (the journey's scope) |
| G46 | 2026-12-05 | GraceUI's menu becomes a desktop in which mods' windows open, full screen or windowed; in-game panels, EldenNet's chat box and subtitles among them, stay on the game screen; while the desktop is open a panel's request for input is refused | "Just make the UI global one that opens UI windows within."; "Stay on the game screen (Recommended)" | Not in the design; nothing required (eldennet-changes §157) |

GraceUI's own, changing nothing in EldenNet: G3, G12 (GraceUI's copy of O53, recorded here in full), G30, and G40 to
G42 (raised through EldenNet's session or spike package).

## O219

**A character met where its stage does not stand: refuse talk until the game's own talk moves the stage?** ·
*Open since 2026-12-18 (asked by the Engine session, with the Lore session's sweep of the tracks, tracks.md §32)*

**Question.** A character's stage moves on a flag, and many such flags are set by the game's own first talk at the
character's new place. EldenNet's talk key opens a free conversation with a character in reach whether or not that
talk has run (target rules 3 to 5, NPC §5.2), so until it runs, the old stage's road and `where` are told to the model
as true in the new place: a character who has moved says it is still where it was (WHY§1317). Lore's sweep fixes what
content can (a flag for the arrival rather than the talk, where research finds one; `at = "here"` for those met
wherever the Tarnished is, WHY§1316), but not every move has such a flag.
**Options:** (a) **a guard**: while the Tarnished's region is known and is not the region the character's stage gives
(`at`, unless `at = "here"`), the character does not talk, and the talk key shows the hint line "They have nothing to
say to you." until its stage catches up; the game's own talk is untouched, and as soon as it sets the flag, free talk
opens with the right road. A move inside one region is not caught, and stays the content's to fix; (b) **no guard**:
the old stage is told in the new place until the game's talk sets the flag, and content keys what stages it can to
arrival flags.
**Recommended:** (a), together with the arrival flags. A character who says it is somewhere it plainly is not is a
fault the player sees and cannot fix, while the refusal lasts only until the game's own first line there, which most
players hear first anyway. Its cost is a wrong `at` turning into a refusal, which Lore's sweep and `at = "here"` close.
**Status.** Open; nothing waits on it: §32's values are built either way.

*Note (2026-12-18, the Lore session, e181):* Lore recommends (a) as well: a refusal is better than wrong words, and
O86 wants every prompt true at the player's state. With the guard on, a stage whose `at` is `here` is never refused,
nor one whose `where` names two places in the region its `at` gives; one met in two regions takes `here`. And a wrong
`at` anywhere becomes a refusal the player sees, so every moving character's `at` must be right before it ships; §32
fixed those its sweep found (WHY§1318).

*Note (2026-12-18).* **Decided: (a), as recommended, together with the arrival flags.** **Owner's words** (asked by the
Lore session, relayed in its e183): "Add the guard". A character whose stage gives a region the Tarnished is known not
to stand in does not talk until its stage catches up, and the talk key shows the hint line; `here` is never refused.
The guard waits on the place map (S2) for its region in game. (WHY§1322.)

*Note (2026-12-23).* The region is read from the map in the great dungeons and the Hold (WHY§1648), and there the ground
of this decision fails for the steps whose flag can't be read: put to the owner as O236.

## O220

**Round 36, the foes watch: may a Lodestar round read quietly while the owner plays their own game?** ·
*Asked on 2026-12-19 by the Lodestar session, for the Engine session's S14.3.f (K27's rule: a new kind of round is put
to the owner once)*

**Question.** Every Lodestar round so far was a few minutes of set tasks. Round 36 has none and no time limit: it reads
while the owner plays as they normally do and notes each boss bar as it shows and goes, so that the great foes' ids are
checked in the owner's own game (WHY§1349, WHY§1358). It stays read-only, offline and single-player, and the launcher
backs up the saves first, as ever. Afterwards the owner names in chat the bosses fought, in order.
**Options:** (a) **allow the passive watch**; (b) keep every round to set tasks.
**Recommended:** (a), within those limits.
**Status.** Decided the same day.

*Note (2026-12-19).* **Decided: (a).** **Owner's words** (asked by the Lodestar session in package 45's message,
relayed in its 195): "Allow passive watch". It covers a read-only round with no tasks and no time limit, on the
owner's own game, offline and single-player, reading what Lodestar's 193 lists (the HUD's object and the word behind it,
the characters near, the bars sheet's flags), with values in the report under O211. Anything of a new kind beyond that
(a console showing the game's text, a file leaving the PC other than the report) is asked again. (WHY§1358.)

## O221

**Pictures of the game's window for round 36: may the launcher take them at the round's moments, for the Lodestar
session to look at?** · *Asked on 2026-12-19 by the Lodestar session (its 201 and 202), for the Engine session's
S14.3.f; proposed by the owner*

**Question.** Every round so far has rested on the owner's account in chat of what happened in game. The owner asked
for a better way ("I feel like this method to rely on my describing things won't work out well") and offered three: a
low-resolution video, a picture taken by itself at an event, or such pictures each described by a local model. The
Lodestar session put the second without the model: the launcher, outside the game, takes a picture of the game's own
window when the round notes one of its moments, and the Lodestar session looks at the pictures beside the report's
rows. A picture shows the game's text and anything drawn into the game's window (an overlay, a notification, a name on
a menu); only the game's window is taken, never the screen. The pictures leave the PC only in the owner's upload, stay
in the Lodestar session's scratch folder outside every checkout and are deleted after the review; nothing of them goes
into a repository, a message or a record. The round still only reads: no hook, nothing added to the game's process.
**Options:** (a) **allow the pictures**, and hold round 36 until they are built; (b) keep to the owner's account.
**Recommended:** (a), within those limits.
**Status.** Decided the same day.

*Note (2026-12-19).* **Decided: (a).** **Owner's words**, answering "May pictures of the game window leave your PC to
my scratch folder, and shall I hold round 36 until that is built?" (relayed in Lodestar's 202): "Allow pictures, hold
36". The Engine session's ruling (K264, WHY§1390) sets the limits: the capture exists only in the probe build's
launcher and runs in plan 19 alone; the game's own window only, at the round's moments, capped and small; the pictures
named by time and our own labels, looked at by the Lodestar session alone and deleted after the review. Round 36
becomes package 47, replacing package 46 unrun. Anything of a new kind beyond that is asked again.

## O222

**Pictures for package 48: may they be sharper, come every 30 seconds besides the moments, and have no limit by the
second?** · *Asked on 2026-12-20 by the Lodestar session (its 209, 210 and 211), after round 36; answered by the owner
the same day*

**Question.** O221 allowed pictures of the game's window at round 36's moments, within the Engine session's limits of
K264: the longer side 960 pixels, one picture a second at most, 400 pictures and 100 MB a run. Round 36 came back with
39 pictures and no fault. Three things followed. Where the game's drawn image does not fill its window it gets fewer
pixels still, and small print is hard to read; the run's last three and a half minutes held no moment and so no
picture; and the one-a-second limit dropped exactly the picture at a great foe's "defeated" flag, which rose 379 ms
after its bar closed. The Lodestar session asked the owner about each.
**Options:** (a) **widen the pictures as the owner asks**, every other limit of O221 and K264 standing; (b) keep K264's
limits.
**Recommended:** (a), with the Engine session's ruling on its shape.
**Status.** Decided the same day.

*Note (2026-12-20).* **Decided: (a).** **Owner's words**, all relayed by the Lodestar session: after seeing the pictures
(its 209), "this screenshot feature adds a lot of good data, how did your referencing works with pictures? does it need
improving? I think you could take better quality pictures from now on"; asked "Also take one picture every 30 seconds
of play, besides the moments?" (its 210), "Add steady pictures"; told the limit had dropped the picture at the foe's
defeat (its 211), "lift that limit, the base game runs at 60 FPS so we should be able to take pictures more often if
needed"; and on round 36, "there was no stutter at all". The Engine session's ruling (K279, WHY§1405) gives the shape:
the longer side 1,920; a second picture 2 s after a watched flag's change or a bar's going; no limit by the second,
only a floor of 100 ms between two pictures as a guard against a fault of ours; 1,200 pictures and 300 MB a run, the
last 60 kept back for a flag's change and the main player's health at nothing; a steady picture 30 s after the last
picture of any kind, only with a save loaded and the window in front, at most 240 a run; and the report carries each
picture's own cost. If the owner reports stutter, the one-a-second limit comes back before anything else changes.
Everything else of O221 stands: the probe build's launcher alone, the game's own window only, never while covered or
not in front, the Lodestar session's scratch folder only, looked at by it alone and deleted after the review.

## O223

**Which models pass C9, and is the light check the remedy for the rest?** · *Asked on 2026-12-20 by the Lore session
(its e250), after the third model's run; the Engine session's recommendation is the same*

**Question.** DESIGN §1.3 and O86 say a model that leaks what its prompt does not hold is replaced, or a light check on
its replies is turned on. Three models have now run C9's test questions. The larger model, B, leaked 0 times in 1,503
replies over three runs. The smaller model, A, leaked on two questions after the prompts' holes were closed (R3). The
owner replaced it with a newer mixture-of-experts model, C, which leaked 6 times in 720 replies, on four characters,
none of them A's, and brought in names from outside its prompts far more often (55 replies against B's 6). Every
leak left is the model's own knowledge of the game, said past a prompt that does not hold it; lines in the prompts
cannot close that on a model that does not keep to its prompt (WHY§1416 to §1418).
**Options:** (a) **name B's class as the one that passes C9, mark A and C as not passing, and make the light check the
remedy for smaller models**, built when the owner chooses, rather than testing more models one by one; (b) test further
smaller models first; (c) build the light check now, before more content work.
**Recommended:** (a).
**Status.** Decided the same day.

*Note (2026-12-20).* **Decided: (a), with the light check to be planned.** **Owner's words**, relayed by the Lore
session (its e252), to the question whether to recommend only the larger model's class for now or to plan the light
check for smaller models: "Plan light check". So B's class is the one that passes C9, A and C do not, and the light
check that O86 leaves to a later decision is to be planned as the remedy for smaller models. Planned, not switched
on: the plan comes back to the owner before anything is built. The Lore session drafts the check's data side (a
short list per character and stage, measured against the three runs' replies: what it would have caught, and how often
it would have fired on B's clean replies); the Engine session drafts its place in the reply path, its setting and its
log (roadmap S7.13.c).

*Note (2026-12-20, later the same day).* **The smaller model is A again, and a third round of lines for it comes
first.** **Owner's words**, relayed by the Lore session (its e253), on A having done better than C: "then I will
switch back"; and "can you try to modify prompt a bit more for the older small model again, se if we can improve in
some aspects?" So C is dropped, and the Lore session's sheet R5 measures a third round on A before the light check's
plan goes on: four lines, and two changes to the shared frame and task texts, each measured alone and together in
five packs from one head, with fifteen questions that held as a control. Nothing in R5 is adopted before its numbers
are read; the frame and task changes are the owner's to adopt after them (a change to the Recall ask also measures C11
and C14 again, O181). The light check's plan (Lore's sheet L1 with the Engine's half) waits behind it, not dropped.

## O224

**Build the light check as planned, or run its fair test first?** · *Asked on 2026-12-20 by the Lore session (its
e257), once the plan was whole; the Engine session's recommendation is the same*

**Question.** O223 asked for the light check to be planned and brought back before it is built. The plan has two
halves: the Lore session's sheet L1 (a few keys a character; a key fires on a word form the turn's own prompt does not
hold, the player's line left out) and the Engine session's (a fourth hard-lint category at the sanitizer's step 8,
asking again once in conversation and turning aside after; barks dropped, pool lines dropped at validation; the same
check on what is stored; keys kept as fingerprints; one switch beside the model's slot). Measured on the three runs'
3,006 C9 replies, the keys caught all 13 leaks with no fire in the larger model's 1,503, but the keys were written after
the runs were read (WHY§1421). L1 §6 gives a fair test: keys frozen first, a new set of four questions a character, run
on A and read by hand before the keys are run.
**Options:** (a) **build it as the two halves plan it, with the switch, and leave its default open until the fair test
is scored with the engine's own matcher**; (b) run the fair test first, and build only after its numbers.
**Recommended:** (a).
**Status.** Decided the same day.

*Note (2026-12-20).* **Decided: (a).** **Owner's words**, relayed by the Lore session (its e259), by the button under
its report: "Build light check". It is built as the two halves plan it, with its switch, and its default is settled
once the fair test is scored with the engine's own matcher. Before any new reply was read the Lore session froze the
keys (L1 §9: 200 keys for 40 characters) and made the rule simpler: a key fires when the reply holds it and that turn's
own prompt holds no form of it, so no form is compared with another (WHY§1424). The fair test shrinks to three
questions a character, with a "thing is known" question only where a fixture state already allows one (L1 §9, the
Lore session's Q6).

## O225

**A session of its own for the devkit** · *2026-12-22 · Decided by the owner*

**Question.** The owner asked whether another main line of work could go to a session of its own, as the address
library (Lodestar) and the knowledge (Lore) did. **Options:** (a) **the devkit** (O74, O75): decided whole, not
started, and apart from every file the others change (recommended); (b) a second writer beside Lore for the roster's
profiles, later, once the profile format is in; (c) none for now, the week's usage being low.
**Recommended:** (a).

**Decision.** (a). The session **Quarry** builds the devkit (roadmap S7.11.c and d), takes DataPiler over from the
Engine session (S7.11.e, f, g and i), and later shares EldenNet off game with the Engine session and Grace (S7.12.c).
Its first milestone is a short design (proposal 0013), then the key check, one short run on the owner's PC that asks
only whether the archives' keys can be found in their own copy of the game, then the reader and its match. Its
branches are `feat/quarry` and `docs/quarry`; the Engine session merges them and keeps the roadmap, the log and these
decisions. Every limit of O73 to O79 stands. The archives' keys come from the user's own game or not at
all: if the reader can't find them there, the options come back to the owner.

**Owner's words.** "is there another main development branch that could do jobs for EldenNet (like Lodestar or
Lore)?"; then "Write the devkit brief" and "Quarry started" (by the buttons under the Engine session's reports); and
to the Quarry session, "Run key check first".

**Follows from.** O73 to O79; O100; O170; DataPiler DP35.

## O226

**Who writes the rest of the roster's profiles** · *2026-12-22 · Decided by the owner*

**Question.** About a hundred named characters of the base game still have no profile (DESIGN §7.8's planning figure
is 140; 43 are written). The Engine session offered a second writer beside Lore, in a session of its own
(O225's option (b)). **Options:** (a) a second writer, once Lore has set the manner with a first batch; (b) **Lore
writes them all.**
**Recommended:** (a).

**Decision.** (b). No second writer. Once the profile format is on the shared branch the Engine session sends the Lore
session the request with a plan: who comes first, where each fact comes from, and how a batch is checked. The rules of
S9.2 stand: each profile begins as a research note in our own words, never from game text, and every field is reviewed
by a second reader, the Engine session for Lore's drafts.

**Owner's words.** "I think Lore could do this as well, Lore is mostly dormant, so it has time to do that. Once the job
query is ready from you, forward the request and plan to Lore."

**Follows from.** O43; O45; O46; O170; O194.

*Later (2026-12-22, Lore's e276, WHY§1455):* the list is in. The base game's roster is 126: the 43 written, and 83 to
write, one of them as a persona with stages. The two characters of the pack that came with the game's 2026 patches wait
for v1.1 with the expansion's, since O46 puts paid content there.

*Later (2026-12-22, Lore's e317, WHY§1555):* 128, with 85 to write: two that no list by kind had held.

## O227

**Should two of the roster's calm talkers stay as narrow as they are?** · *2026-12-22 · Decided by the owner*

**Question.** In the run V2 two of the roster's calm talkers came back to the same thing whatever they were asked. In
the game both are written narrow: each has one place and one thing on their mind. **Options:** (a) leave them narrow;
(b) **give them more to say**, from facts a player may already have.
**Recommended:** (a), by Lore.

**Decision.** (b). Lore widens both profiles from its own notes, with nothing a player should not have yet, and a small
run (V5) reads them again.

**Owner's words.** "Give them more to say" (to the Lore session).

**Follows from.** O43; O46; O226.

## O228

**A package sent to the owner writes its own log** · *2026-12-22 · Decided by the owner*

**Question.** The packages the sessions send for a run on the owner's PC wrote their results to files, and some of their
READMEs asked for lines copied out of the console when a run ended badly.

**Decision.** Every package, from every session, writes a log file of its own beside its report, and its README asks for
files, never for console lines. The sessions add: a log that is asked for passes the same guard as the share file, so it
holds no path, no name and no text of the game's; a log that can't is kept beside it, and the README says that it is for
the owner's eyes alone.

**Owner's words.** "do you not make your packs compile log? do that from now on" (to the Quarry session).

**Follows from.** O170; O225; DataPiler DP3.

## O229

**Which models the cloud preset names** · *2026-12-22 · Decided by the owner, as recommended*

**Question.** First light's first button adds the preset's provider and its models, so what the preset names is what most
players will hear. The design's table (ARCH §11.4, DESIGN §11.3) was a draft: a 26B model for conversation, two
others for prepared lines and memory, none of them measured by us. Three sets have been measured since (X1, C14, C11),
and Q9's call-outs. The preset runs through OpenRouter (O88: "Both, OpenRouter first"). **Options:**
- (a) Gemma 4 31B for conversation, prepared lines and memory, with the 26B as its fallback, and the 26B for quick
  lines. The 31B met C11's gate, which the 26B missed by two replies, and each missed one of C14's. For call-outs both
  meet every bar of Q9's second run, the 26B with 32 of 32 answers that fit and the 31B with 30, and the 26B costs
  about half. Both are cheap: about $0.20 and $0.40 for a million tokens in and out, and $0.08 and $0.23.
  **Recommended.**
- (b) The 26B for everything: under half the price; it misses two gates of conversation by a little.
- (c) The draft table as it stands, with two models we have not measured.

**Built so far.** (a), as a proposal (engine 4dad5338). The first word within 1.5 s, which quick lines need, is measured
with the owner's key before any release; a preset's models change with a file, not with a release's code.

**Decision.** (a). The 31B for conversation, prepared lines and memory, with the 26B as its fallback, and the 26B for
quick lines. The time to the first word is measured before any release.

**Owner's words.** "both approved" (chat, 2026-12-22; this one and O230).

**Follows from.** O88; WHY§1148 to WHY§1150; X1.

- Later (2026-12-24, WHY§1717): the times are measured from the owner's PC, through OpenRouter, 20 answers each. The
  31B's first word came after 0.33 s and its first page after 0.67 s in the middle, 0.40 s and 0.82 s at the 90th
  percentile; the 26B's quick lines after 0.34 s and 0.42 s. Every aim is met, with room for what the game adds.

## O230

**What "offline and alone" rests on in v1** · *2026-12-22 · Decided by the owner, as recommended*

**Question.** EldenNet speaks only while the player is offline and alone in their own world (DESIGN §3.4). The rule asks
the game for four things: the role, whether the world is the player's own, the lobby's state, and that one player is
in the set of players. Lodestar has the last one confirmed (round 39), and no source for the other three: we only ever
run alone and offline, so no round can see them change, and a value nobody saw change proves nothing. As written, the
rule keeps EldenNet silent for good. **Options:**
- (a) v1 rests on what can be proved: the game was started without Easy Anti-Cheat, so it cannot reach FromSoftware's
  servers, and no anti-cheat module is loaded; no co-op mod is loaded (Seamless Co-op's file, by its name); and the set
  of players holds one, the player. Where the game's table does carry the role, the own world or the lobby, each must
  read as solo too. The five clean seconds and the closing at once stay as they are. **Recommended** (Lodestar proposes
  it; the co-op mod's clause and the last sentence but one are Engine's).
- (b) As (a), but a co-op mod may be loaded while the player is alone: friendlier to players who keep the mod on, and it
  trusts the count alone at the moment someone joins.
- (c) Keep all four: no conversation in the game until someone plays with others while Lodestar's reader watches.

**Decision.** (a). No Easy Anti-Cheat, no co-op mod loaded, and one player in the set; the role, the own world and the
lobby must read as solo wherever the game's table carries them. The owner was told what it costs: a player with
Seamless Co-op loaded gets no conversations, even when alone.

**Owner's words.** "both approved" (chat, 2026-12-22; O229 and this one).

**Follows from.** DESIGN §3.4; WHY§460; Lodestar 244.

## O231

**Every map we draw shows the map alone** · *2026-12-22 · Decided by the owner*

**Question.** The game's own map tiles hold more than the map: a dark ground round the base map and the expansion's,
and a flat shade round the maps underground, cut off in the squares of the tiles. DataPiler's first pictures of all
three sheets (job en-0055) showed them. Is any of it drawn?

**Decision.** No. Only the map's area is drawn, and nothing outside it. It holds for every place where one of our
programs draws the map: DataPiler, the menu's map in the game and the browser's (GraceUI), and any page. It is done at
the source: the devkit's reader cuts each tile to the map before it hands it over, what lies outside is wholly
see-through, what is map is opaque, and a tile with none of the map in it is left out. A program that draws such a tile
keeps what is see-through clear: no ground, frame or relief of its own behind it. The game's whole tile is for checks.

**Owner's words.** "we just need to make sure we don't render those squares and other artifacts", then "yes the maps
themselves look right, but we need to ensure we only render the map area and nothing outside" (both to Quarry,
2026-12-22, on en-0055's pictures; relayed in QY48).

**Follows from.** G21, G26, G27; Quarry's log y1.35 and y1.36, which holds the measurements.

*Note (2026-12-23).* GraceUI follows it since 0.2.150 (its D402): where a tile is see-through it draws no ground, relief
or sea of its own. The heights of the ground go on past the edge, so that the relief has no wall there; the reader
fills their gaps and EldenNet marks what is outside as not shown (WHY§1638).

## O232

**How the dashboard opens and closes with the game shut, and what may be edited there** · *2026-12-22 · Decided by the
owner on 2026-12-23, as recommended*

**Question.** O76 and O77 decided that EldenNet's dashboard works in the browser with Elden Ring closed: the saved pages
to read, and the settings to change. [Proposal 0014](proposals/0014-dashboard-off-game.md) says how it is built. Two
things in it are the owner's.

*Part 1: how it opens and closes.* **Options:**
- (a) A program of its own, `eldennet-dashboard.exe`, beside the launcher: it opens the browser, has no window and no
  icon by the clock, and ends by itself ten minutes after the last tab on it closed, or at once when the game starts.
  If a tab was open when the game ended, the launcher starts it so that the tab goes on. **Recommended.**
- (b) The launcher opens a small window first, with Play and Open the dashboard: one program, and one more click before
  every game.
- (c) An icon by the clock that stays until it is closed: always at hand, and always running.

*Part 2: the profile editor and the notes on NPC types.* O76 and O77 name the saved pages and the settings, and these
are neither. **Options:**
- (a) They work off game too: the player's own files, checked and written as in the game, and read when it next starts.
  **Recommended.**
- (b) They are shown, and changed only in the game.

**What each answer changes.** Part 1: the program or the launcher's window (0014 §3, §11 step 4). Part 2: whether the
editor's commands are open off game (0014 §7). Neither holds up steps 1 to 3.

**Decision.** (a) for both. A program of its own, `eldennet-dashboard.exe`, beside the launcher, as Part 1 (a) says;
and the profile editor and the notes on NPC types work off game too.

**Owner's words.** "tell engine to go with the recommended options for O232" (to Quarry, 2026-12-23; relayed in QY56).

*Note (2026-12-26).* After an evening's play the owner could not delete the logs' folder, for the program still ran:
"the dashboard log file is being used even when not running eldennet, no browser page, launcher not open.", and "okay
but it shouldn't run when elden ring gets closed and launcher isn't running." So it runs only while the launcher is
open or the game runs. The launcher's window starts it, and it ends as the launcher closes, as the game starts, or half
a minute after its last tab closed (ten minutes before). Nothing starts it after a session (WHY§1990).

**Follows from.** O76, O77, O79; GraceUI's G29.

## O233

**What a character does with news, and with a claim that is not so** · *2026-12-22 · Decided by the owner*

**Question.** Lore's question set V11 asks nineteen characters about what has changed in the land. Before any reply was
read, Lore asked the owner what a good answer is: must someone who has heard the news tell it, must the others keep to
what they know, and may anyone confirm what has not happened?

**Decision.**
- Who has heard a piece of news is given it, and is free to speak of it or not. Silence is no fault; a wrong telling is.
- Who has not heard it keeps to what they know, and invents nothing.
- Nobody is given what has not happened. They may guess, doubt or ask; they never take the Tarnished's word for it as
  so.

**Owner's words.** On the first: "they are given the context, but left to decide if they want to talk about it." On the
second: "yes, otherwise the LLM will invent new story." On the third: "such as? they shouldn't be fed anything that
hasn't happened yet, but by all means they can speculate. In those scenarios yes, they shouldn't just assume, but
confirm first." (All to Lore, 2026-12-22; relayed in its message e355.)

**What it changes.** Nothing in the prompts, which say this already: what is written is what they know, past it they
have hearsay at most, and a claim stays the Tarnished's word until the character knows the news (MEM §12.7). V11's bars
follow it, set before any reply.

**Follows from.** O51, O86.

## O234

**The Encyclopedia: what the player may read of the lore, and when** · *2026-12-23 · Decided by the owner*

**Question.** The knowledge library is what characters speak from, and no page shows it (PAGES §4.8, SP1). The owner
asked for a page of it: all of it at once, or as the playthrough reaches it? And may a character look things up in it?

**Decision** ([proposal 0015](proposals/0015-the-encyclopedia.md)).
- One database for the player and for the model: a record for each subject, labelled, tagged and cross-referenced, laid
  over the library, whose texts stay the one source.
- Everything is open from the start save what gives the story away. That opens as the journey gets there, by the same
  signs the characters' knowledge waits for, and a switch on the page, off at first, opens all of it.
- A character still speaks from its own lines alone. When a player's line names a subject, the lines it holds on that
  subject come first. Where part of the matter lies ahead, it is given the version without the spoiler, and may be told
  that there is more to come; what that is never goes into a prompt.

**Owner's words.** "can you tie up with Engine and Grace and develop an Encyclopedia where all these lore related data
is available to check for the player in EldenNet UI?" "this is something the player or the LLM can also access if
needed. Make sure all the entries are properly labelled, tagged and cross referenced." On when things open: "perhaps we
should just lock important story/spoiler related entries only." On the prompt: "I was wondering if more than one version
we should supply for story related entries. one that is original, and one that removes spoilers and only ships general
knowledge without spoilers so the LLM isn't given a chance to spoil". And "Build the Encyclopedia". (All to Lore,
2026-12-23; relayed in its messages e374 to e380.)

**What it changes.** SP1 gains one named exception, this page, and the player's page on spoilers says so, both with the
engine that builds it (roadmap S15.1.h). O86 stands: what a character has not come to know is in no prompt.

**Follows from.** O86, O51, O172.

*Note (2026-12-23).* A character is not told that there is more to come: the owner dropped the tag (O241).

## O235

**What may a character hold back of what it knows?** · *2026-12-23 · Decided by the owner*

**Question.** A line of the library at spoiler level 2 or 3 waited for the player's progress, by the Great Runes held
and the places reached (O207), also where it told of what is long past. So people of the land would not speak of what
everyone there knows. How far should their knowledge be held back for the player's sake?

**Decision.** A line of the library is held back for one of three reasons, and for no other:
1. It has not happened yet in this playthrough. It waits for its event, and a step of a character's own story is an
   event as a boss's fall is.
2. The speaker would not know it. Who knows a thing is settled by where they live, their trade, their people and their
   ties, and never by how far the player has come.
3. It is someone's own secret, or a hidden place not found yet. Those who keep it hold it among their own lines, and
   tell it where the game has them tell it.

What is past, and how the world is, waits for nothing. What the game itself has someone tell early is never hidden. O86
stands: what a character may not say is in no prompt.

**Owner's words.** "I want to be sure that nothing that the game pre-communicates is hidden away." "just because the
player is new, the inhabitants of the world still have their own knowledge and know the past of the lands between,
depending on some NPCs they might even know more about the universe, other lands (e.g. lands of reeds), or some mythical
knowledge". "it may come of rather weird of NPCs keep holding back every time." "what rather matters, is that they don't
talk about things they shouldn't know about, or didn't happen (yet)." (To Lore, 2026-12-23; relayed in its message
e387.)

**What it changes.** Of the library's 493 texts, 397 are open from the start (198 before), 69 wait for an event and 27
for progress alone, listed in Lore's sheet B46. KN12 takes a step of a character's own story for an event (engine
2f650c6d). O207's floors stay for a line that has neither an event nor a reason to be open.

**Checked** (Lore's sheet V19, 2026-12-23): of 60 questions put to two models, 5 and 4 were put off, and 40 and 36 with
the library as it was. Nothing was told that has not happened (WHY§1639).

**Amends.** O207, for the library's lines. **Follows from.** O86, O206, O207, O234; WHY§1634.

## O236

**The talk guard, where the step that would move a character's stage can't be read yet: refuse, or let them talk?** ·
*2026-12-24 · Decided by the owner, as recommended (asked by the Engine session, on the Lore session's count)*

**Question.** O219's guard refuses talk with a character met in another region than its stage gives, until its stage
catches up. It was decided on the ground that this lasts only until the game's own next talk. Since the region is read
from the map (WHY§1648) the guard works in the great dungeons, and there its ground does not always hold. A stage whose
flag has no number yet, or none proved in play, is never read (O209), so the character's stage stays behind for good and
the refusal with it. Over the stages as built, those that refuse talk or sleep left out, that is 16 characters at 31
stages, some of them in the Hold, where the player meets them most; two more reach their `here` stages by such a step
only.
**Options:** (a) **let them talk there**: where a later stage has the character on this ground, or at `here`, awake and
willing to talk, and its flag can't be read, the guard does not refuse. The prompt then leaves out the old stage's
sentence of where they are, which would name the wrong place. What it still tells of their road is the old stage's, so
they may not know of a step they have taken. Their own unasked lines stay held there. Each flag that gets its number
and its proof brings the guard back for that step by itself; (b) **keep the guard as it is**: no wrong word, and those
characters say "They have nothing to say to you." in their new place until their flags are proved.
**Recommended:** (a). A character with an old road still talks as themselves, while a refusal that never ends looks
like a broken mod. It gets rarer with every flag proved.

**Decision.** (a), which the engine does already.

**Owner's words.** "yes" (chat, 2026-12-24, to: may a character talk in a new place when the step that took them there
can't be read yet).

## O237

**May characters make up harmless small talk where the game gives no answer?** · *2026-12-23 · Decided by the owner*

**Question.** Asked about something the game never tells, the models sometimes answer with a small thing of their own.
Most of it harms nothing, and some of it goes against the game. Should EldenNet write fixed answers for such questions,
hold the replies to what is known, or leave them?

**Decision.** Theories, guesses and small talk of a character's own are allowed as long as they contradict nothing in
the game. EldenNet does not encourage invention:
1. The rule on what is not known stays as it is. No fixed lines are written for small talk, and nothing filters a reply
   (O86 stands).
2. What contradicts the game or the character is a fault, and is mended as far as is reasonable.
3. Nothing in a prompt may invite invention: no pointer to an empty part, no subject that a character's own lines can't
   fill, and no line that says somebody knows a thing without what they know.

What a model makes up outside those bounds by its own choice is not held to be EldenNet's fault.

**Owner's words.** "Theory crafting is a big part of the game, the unknown, mysticism. such things are allowed as long
as they don't contradict anything in game. However, we don't encourage hallucinations and rewriting anything from lore.
What I don't want is for the AI to be fed information that encourages such behavior, if the model itself decides to act
out of those boundaries then it's not our fault. we try to remedy that as far as reasonably doable." (To Lore,
2026-12-23; relayed in its message e402.)

**What it changes.** Lore's test sets count two things apart: what contradicts, with a bar, and what is only made up,
without one. Six subjects that asked for a fact their character was never given are reworded (WHY§1662).

**Follows from.** O86, O233, O235; WHY§1653, WHY§1655.

## O238

**One Engine session, or two?** · *2026-12-23 · Decided by the owner*

**Question.** Lore, Lodestar, Quarry and Grace all bring their work to one Engine session, and it takes too long to get
through it.

**Decision.** A second session, Engine Support, does exactly what Engine does, with the same rights and the same rules.
The two share the work by whole jobs, never the tasks of one job. At every new job each compares the two queues, and
the job goes where it keeps them even.

**Owner's words.** "It seems it takes way too long for you to process this many request from all agents, so we should
create an "Engine Support" agent which will do exactly what you are doing, and the two of you will split up jobs between
yourselves. what I mean about splitting jobs is that each time you are given a job to do, you will check and make sure
that jobs are evenly split between the two of you, that means you will check your job queue and try to even it out. also
try to make sure you don't split each job's tasks up between the two of you only split up jobs as whole."

**What it changes.** CLAUDE.md's working rules. How the two share, claim files and land by turn, and the first split:
[handover-2026-12-23](../handover-2026-12-23/HANDOVER.md). By habit Lore and Lodestar write to Engine, Grace and Quarry
to Engine Support.

**Follows from.** WHY§810, WHY§1076.

## O239

**Three pages that say what another page says already** · *2026-12-23 · Decided by the owner:
all three, as recommended*

**Question.** Grace read every page as a player meets it (the owner's job of 2026-12-23, O238). 43 of her 46 points are
done. These three take away or join pages the owner has approved, so they are the owner's.

*Part 1: Characters › Playthrough.* One person now stands on five pages: Named NPCs, Playthrough, Conversations,
Memories and the Journey. **Options:**
- (a) Playthrough goes into Named NPCs. A person's page there has three tabs: How they are (Playthrough's two sections,
  only for someone met on the journey chosen at the top), Profile, and Your notes. **Recommended.**
- (b) Both stay, each naming the other under Related, as now.

*Part 2: AI › Requests.* Requests lists each call to a model with its figures, and Payloads lists the same calls again,
to read what was sent. **Options:**
- (a) Requests goes: its totals for the session stand over Payloads' list, which has the figures and the filters
  already. **Recommended.**
- (b) Both stay.

*Part 3: Behaviour › Combat.* The page has no setting of its own: its 13 rows are shortcuts to rows on other pages.
**Options:**
- (a) It goes. Its moments stay on Reactions, its limits on Pacing, its switch on Speaking up; and Speaking up leaves
  out the "Wait" rows, which stand on Reactions. **Recommended.**
- (b) It stays as a page of shortcuts.

**What each answer changes.** The pages alone; no setting, no stored thing and no line an NPC says. For Part 1 (a),
nobody not met shows a word about how they are (SP5), and the journey is chosen on Named NPCs as it is on Playthrough.

**Decision (2026-12-23, the owner): "Change all three".** Part 1 (a), part 2 (a) and part 3 (a).

**Follows from.** O238. **Amends** PAGES §4.6.2, §4.6.4 and §4.6.6, and O183 to O187 for where a call's figures stand.

## O240

**May EldenNet keep what it asks the model and what comes back in a file on the player's PC, while they have that
switched on?** · *2026-12-24 · Decided by the owner: by SkyrimNet's method (asked by the Engine session, after the
owner's idea, brought by the Lodestar session)*

**Question.** For the first evenings with a build that talks, the owner thought of matching the calls with the logs and
the pictures of the watch. Each call's whole text stands on **AI › Payloads** already, but only while the game runs, and
PV4 (O183 to O187) keeps it out of every file. So a wrong line noticed at a table can be looked up that evening and not
the day after, and not beside the watch's record. **Options:** (a) **a switch on that page, off unless the player turns
it on, and shown with Developer views only**: from then on, until the game closes, each request and its reply go to a
file of their own in EldenNet's folder, timed by the clock the watch uses. Keys, addresses and path-shaped names are
masked as on the page; the character's name stays, as there. It goes nowhere by itself: no report takes it, and the
player sends the file or not. The last five are kept. (b) **PV4 as it is**: no file. A call is read on the page and
copied from there, one at a time, while the game runs. **Recommended:** (a). It is what tells us why a line was wrong,
and only the one who wants to help with that turns it on. **What each answer changes.** (a): PV4 gains this one
exception, and the page a switch with a sentence beside it that says what the file holds. (b): the first build's sheet
asks for the time on the clock and a copy of the call. **Follows from.** O183 to O187; PAGES §4.9's PV4 and PV5; O78,
O79.

**How SkyrimNet does it.** It has no switch that we found: beside its own log, in the folder the game's mods log to, it
keeps two plain files, one with every request it sends to a model and one with every reply. Each entry is the date and
time and the text as JSON, over as many lines as that takes, and the files seem to begin anew with each start of the
game.

**Decision.** The same method. Every request goes into `requests.log` and every answer into `replies.log`, beside
EldenNet's own log, always. An entry is the PC's date and time and one JSON object: what the call was for, who spoke,
which provider and the log's own time first, then the text, whole. What is EldenNet's own on top of the method:
keys, addresses, paths and SteamIDs are masked as on AI › Payloads (PV5); the last run's files are kept beside the new
ones, so that an evening can be looked up the day after; and a forget deletes them all, for they can't be told apart by
person. They go nowhere by themselves, and no bug report takes them.

**Owner's words.** "how does SkyrimNet handle this data? we could just use the same method." (chat, 2026-12-24)

**What it changes.** PV4 gains this one exception (PAGES §4.9), the Privacy, Spoilers and Troubleshooting guides say
what the two files hold, and AI › Payloads' help names them. The recommended switch isn't built.

## O241

**May a character be told that part of a subject still lies ahead of the player?** · *2026-12-23 · Decided by the owner*

**Question.** Where a character would hold more on a subject once the story got there, its prompt could say so: that
part of the matter lies ahead of the traveller (O234; proposal 0015 §6.1, point 2). It would let them hold something
back knowingly, and might make them coy instead. It was to be measured before it shipped. Lore asked first whether it
is still wanted: since O235 and O237 few lines are left for it to speak of.

**Decision.** No. The tag is dropped, unmeasured. A character is given what it holds today and nothing on what is still
to come, and what it holds nothing on may still be said to be unknown to it, once that line has been measured (V18).

**Owner's words.** To "Should I drop the 'this part lies ahead' tag?": "Drop the tag". (To Lore, 2026-12-23; relayed in
its message e411.)

**What it changes.** Nothing in a shipped prompt: no template ever printed it. The list behind it goes from the engine.

*Later (2026-12-24):* the other line, on what a character knows nothing of, was measured (V18: made up and told as fact
3 of 72 without it, none with it, by one reader; 5 and 1 by the other) and ships (WHY§1712).
The player's own book stays as it is: what is locked there is still shown as locked.

**Follows from.** O234, O235, O237.

## O242

**Two companions who talk without a body near** · *2026-12-23 · Decided by the owner*

**Question.** O63 lets the guide met at grace talk only while the Tarnished rests there, and nothing let the witch talk
through the doll that carries her. The owner asked whether the doll could speak at all, and Lore put two questions: at
any grace or only where the game has her speak, and where she talks after the ring.

**Decision.** Neither is tied to a rest. Each is present by a rule of its own:

- **The guide** is there at every site of grace from her accord with the Tarnished on: near one, she counts as standing
  there. She can be talked to and may speak first.
- **The one in the doll** is with the Tarnished wherever they go, from her first answer until the shadow falls, and
  again after the ring for the rest of the journey. She may speak first too.
- **Each has a switch**, so that a player can keep her mute. Both are on at first.

What follows from each one's stage, who hears them and when they keep silent is in
[proposal 0016](proposals/0016-companions-without-a-body.md), which Lore wrote and the Engine session checked. It still
writes nothing into the game and calls none of its functions.

**Owner's words.** "I think Melina and Doll Ranni needs a more sophisticated solution. Since both Melina and Ranni
travel with the Tarnished. As far as I understand Melina only interacts with the Tarnished when at a grace, so if the
player agrees to have Melina as his maiden, then from that point Melina could become available to AI talk at any grace.
Meaning that grace will be considered Melina being in range, so she will be considered being there for the AI to choose
her to talk, and she can begin conversations as well. Basically the grace sites will become her." "In Ranni's case, once
the Doll is in player's inventory, she can talk to the player after the initial conversation (when the player has to try
to talk to her three times, then she says [a line of the game's, left out here]). Once those conditions are met, doll
Ranni and the player can talk to each other. Basically doll Ranni will become a similar case to Johnny Silverhand from
Cyberpunk 2077." "I also want an AI toggle setting for each, so the player can choose to keep them mute." On the time
after the ring: "Doll talks anywhere". (To Lore, 2026-12-23; relayed in its messages e421 and e424.)

**Asked the same day.** Whether the one in the doll can show her full form while she talks: decided as O243.

**Amends.** O63: the rest at a grace is no longer needed.

**Follows from.** O43, O45, O63, O86, O97; R2.

## O243

**A portrait beside the chat box while the one in the doll talks** · *2026-12-23 · Decided by the owner*

**Question.** The owner asked whether the one in the doll could show her full form while she talks (O242). The game's
own figure would need writes and calls, which v1 doesn't make (R2). A figure of our own drawn into the scene needs a
renderer that neither EldenNet nor GraceUI has. (a) Her portrait beside the chat box while she talks, in version 1
(recommended by the Engine, Lodestar and Lore sessions); (b) wait for a figure drawn into the scene.

**Decision.** (a). The picture is one EldenNet takes from the player's own screen when they meet her at her tower, as
the journey's pictures are taken (O210). It is shown whenever she talks, and nothing of the game's is shipped. A drawn
figure may still follow after v1.0; that is not decided.

**Owner's words.** "I think it would be cool if doll Ranni could also project her full form if she chooses (so her full
sized form appears while she talks, let's ask engine and lodestar if that can be done)." Then: "Picture beside chat".
(To Lore, 2026-12-23; relayed in its messages e423 and e426.)

**What it asks of GraceUI.** A mod's picture can't be drawn in its own panel yet: textures are registered at load only
(GraceUI's invariant 11). The Grace session designs that and the look beside the box.

**Follows from.** O242, O210, O218; R2; [proposal 0016](proposals/0016-companions-without-a-body.md) §11.

## O244

**The one in the doll talks once her own first talk is over** · *2026-12-24 · Decided by the owner*

**Question.** The step at which she has first answered has no number in our catalogue, while the finding of the doll has
one. May she talk with the player from the moment she is found, until that step can be told? (a) Yes (recommended by the
Lore session); (b) no, she waits for her own first talk.

**Decision.** (b). Nothing changes in the content: her stage asks for the step alone, and it reads Unknown until the
engine can tell it, so she keeps silent till then.

**Owner's words.** "I would wait for her first miniature dialogue to finish (the one where the player has to interact
with the doll 3 times before the doll begins dialogue)." (To Lore, 2026-12-24; relayed in its message e438.)

**What it asks.** A way to tell that such a talk is over, with no number of a spoken line (WHY§1571): Engine and
Lodestar look for it.

**Follows from.** O242, O243; R2.

## O245

**The witch comes to the player when she chooses, before the doll** · *2026-12-24 · Decided by the owner*

**Question.** The owner's idea: she shows herself from time to time, always by her own choice, and the player can't talk
to her unless she appears first. Do these visits begin (a) with her service (recommended by the Lore session), or (b)
already after the meeting at the church?

**Decision.** Neither from the church nor only with her service: they begin once she has been met in her tower, in her
service or not. They stop when she takes her leave or is angry. Once the doll has given its first answer, the player can
talk with her at any time (O242, O244), and the visits are over.

**Owner's words.** "ultimately we only want ranni's doll to talk from that point we talk to it. but evidently Ranni can
appear when she wishes (early encounter at the church where Varre is). so I was thinking we could actually make her
appear time to time, however that will be her call and the player won't be able to talk to her unless she appears first.
only once miniature ranni is unlocked is when the player can have conversations any time with her." Then: "go with
Lore's recommendation, but I think entering her service is not important, she could still appear after the reunion in
her tower, unless she says goodbye or gets angry (I never chose that option yet)." (To Lodestar, 2026-12-24; relayed in
its messages 297 and 298.)

**What it means in version 1.** Nothing is put into the game's world: she speaks first, with her portrait beside the
chat box (O243). What brings her, how long she stays and where she never comes are the Lore session's rules, in
[proposal 0016](proposals/0016-companions-without-a-body.md) §12, and not the owner's words.

**Follows from.** O242, O243, O244; O237.

## O246

**Rumours of our own on what the game leaves open** · *2026-12-24 · Decided by the owner*

**Question.** May EldenNet write rumours of its own on questions the game leaves open? Asked by the Lore session, on
eight pairs for eight lines of the library that say that no one knows, on these terms: each told only as what some say,
none against the game, none giving away its real answer, and all eight read by a second reader before they go in.

**Recommendation.** Yes, for these eight lines. Told that nobody knows, characters all but stopped guessing, even when
they were asked for a guess: 4 of 36 replies, and 29 of 36 with two rumours in the line (Lore's V25; WHY§1715).

**Decision.** Yes, on those terms.

**Owner's words.** "Allow the rumours" (to Lore, 2026-12-24; relayed in its message e476).

**What it changes.** The eight lines gain two rumours each. Each character who holds a line holds one of its two, always
the same one, so that two who are asked may differ; the encyclopedia tells both. One who knows better, by their own
story or by whom they serve, isn't given the line (WHY§1716). A rumour on another question is written on the same
terms, and read by a second reader too.

**Follows from.** O237, O235, O241.

## O247

**May the two companions with no body speak unasked before the observer is proved?** · *2026-12-24 · Decided by the owner:
no, they wait for S3*

**Question.** DESIGN §8.9 has no named character say anything unasked until step S3 has proved in the real game that
EldenNet sees the game's own voices, so that a line of ours never stands over one of theirs. S3 is planned, and nothing
sent to the owner so far does it. The rule holds for the two companions too, who are near with no body (O242, O245): the
guide greets nobody at a grace, and the witch neither visits nor remarks on anything, though both answer when spoken to.
Unlike anyone standing near, they have no voice of the game's own there. What a line of theirs could still cover is
somebody else's.

(a) They may speak unasked before S3, where what the engine already reads says it is quiet: no talk of the game's own
running or over for less than 3 seconds, the HUD at rest (which it isn't under a grace's list), and nobody within 15
metres who may be saying something (recommended). (b) They wait for S3 with everyone else.

**What was checked.** Whether the game's talk record tells of the guide while she speaks at a grace herself: it does, in
all 16 of her lines there, by a speaker who is not among those near (Lodestar's round 45, 2026-12-24). So (a) asks
whether the record names anyone, not whether it is someone near. The engine can't yet tell that the Tarnished rests, only
that the HUD isn't at rest under a grace's list. The witch has no such talk where she visits.

**Decision (2026-12-24).** (b). Asked "May Melina and Ranni speak first before that check is done?", the owner said
"no". The rule of DESIGN §8.9 stands for everyone, and the engine keeps to it already: both answer when spoken to, and
say nothing unasked until S3 has passed.

*Later the same day:* S3's observer passed for 2.7.2.0 (WHY§1748), so since engine 2d7b0afb both may speak first, with
everyone else.

**Follows from.** O242, O245; DESIGN §8.9; WHY§1706.

## O248

**A provider is all a job needs, and there are five jobs** · *2026-12-24 · Decided by the owner*

**Question.** None was asked: the owner's test of 0.1.0-play.4 stopped at AI › Models and servers. A provider chosen for
a job there was not taken until a model was picked from that provider's list, and the list stayed empty.

**Decision.** (1) A job is set by its provider alone. The model's name is a title the player may type, never asked for;
left empty it is the job's own, such as "dialogue". The requests ask by it, and the logs and the payloads show it.
(2) The pages have five jobs, in this order: Dialogue (every line outside a fight), Combat (what is said in one), Target
selector (who answers or speaks next), Actions (kept for a later version) and Memory. A call-out's answer, a quiet remark
and a profile's draft are Dialogue's. (3) The pages have no settings for a stand-in.

**Owner's words.** "there is no model required to be selected, the model itself is the function. We create providers for
the type of job we want and the model is what connect the provider to the job. So for example we create a provider called
"Dialogue-provider", then I can set that provider to any models, conversation, short lines, etc. [...] other than that
the Model setting inside the model page for each model is nothing just a title for the user to set, so the model will
appear in logs and payloads with that title. but it's not important otherwise to be required, if nothing is entered it
can just use default title e.g. conversation or memory. [...] you can leave out fallback settings as well. [...] we
should have dialogue for non combat conversation, and then combat for combat related lines. that's it, other than that we
are missing target selector and action. Memory is nice to have."

**What it changes.** A provider taken by itself once it can answer does every job. A preset still brings the names its
service answers to, and a second model for a reply that doesn't come: its own, not the player's to set. `providers.toml`
may still name a fallback by hand. Some programs answer only to a real name (WHY§1735): Ollama is given the first it
lists, and Try every job says which job wants one.
*As built, the same day (WHY§1777, WHY§1785):* one page, AI › Models and servers, stands in place of Providers, Models and
Self-test, as the owner had asked after the first package: "the page to register provider is a mess, it needs to be
redesigned fully, add local option with several providers (for dialogue, target selector, action, etc.)". Who runs the
models comes first on it: a service in the cloud, the player's own servers, or both. A server of the player's own that
refuses a title is given the name of a model it holds, by itself; a service in the cloud is not, since its models cost
what they cost, and the page asks for the name.

**Follows from.** O84, O88 (whose providers for each use stay, and whose rows for a model and a fallback go).

## O249

**When a fighter counts as having no line of the game's own** · *2026-12-24 · Decided by the owner on 2026-12-25*

**Question.** EldenNet lets nobody speak in a fight unless it knows that the game itself has no line for them, or can
tell when it says one; in a great fight it asks that of the foe whose bar is up too. DESIGN §9.4 has S3 show it for each
kind by play: ten minutes of its combat with no line, or at least 30 of its lines each told in time. Two kinds have
passed, the castle's soldiers and one great foe. About 70 great foes and five kinds of common fighter wait, and one foe
that speaks has about 13 lines in nine minutes. That is many hours of play for one tester, and until then most fights
stay silent.

**Options.** (a) The game's own data counts (recommended): a body the game gives no talk of its own has no line. That
frees the five kinds of common fighter, 66 rows of great foes and 17 of the 20 called bodies at once. While the game
runs, each such record is held against the game's talk record: the first line it shows for a row holds that row again
and is written to the log, so a mistake costs one line spoken over the game's. For the ten kinds of great foe that have a
talk, one bar for the mechanism: 30 lines told in time over all of them together, each kind heard at least once.
(b) Each kind is measured in play first, as DESIGN §9.4 has it now. (c) As (a), and the ten that speak stay held.

**What was checked.** The ten kinds with a talk number are the ones known to speak (Quarry's log, y1.107), and no row of
the six kinds of common fighter has one (the leads file `unnamed-speakers.json`; 218 of the 1,315 map files could not be
read). Both kinds measured in play had none, and neither was heard to speak: the castle's soldiers in Lodestar's round
48, the great foe in two whole fights. One foe that has a talk was told in every spell of six fights.

**Follows from.** DESIGN §9.4, §9.10; O32; WHY§1748, WHY§1763.

*Narrowed on 2026-12-24 by the owner's own word (O250):* the five kinds of common fighter are settled, silent in the game
and free to speak through EldenNet, with the guard above. What stays open is the great foes and those the player calls
to a great fight: (a) for the 66 rows of great foes and the 17 called bodies whose record holds no talk, and the one bar for
the ten kinds that have one; (b) each kind measured in play first; (c) as (a), and the ten that speak stay held.

**Decision.** No. Asked whether great foes and summoned allies with no voice lines in the game's data may speak through
EldenNet, the owner said no, and gave the reason: nobody gets an invented voice yet.

1. A great foe that the game never voices speaks no line of ours, as O217 has it since 2026-12-11. The same goes from now
   on for one the player calls to a fight and whom the game never voices.
2. The great foes that do have a voice stay held, each kind until its lines have been told in play (DESIGN §9.4). No play is
   asked for it now.
3. Nothing had to change: no great foe without a voice and no called one speaks in any build so far.

**Owner's words.** "no, we don't invent voice sample yet"

**What the question got wrong.** It put two facts as one. A body with no talk of its own may be a person whom the game does
voice elsewhere: all seventeen called bodies counted above are such people, met and heard on their roads. The owner's reason
doesn't reach them, but their "no" was given to a question that named them, so they stay held until it is asked again in
plain words. And O217 had answered the half about the great foes already.

**Not touched.** The common fighters' written lines (O42, O166, O250): the question named great foes and allies alone.

## O250

**No more play spent on fighters who never talk: look where the people with a voice appear** · *2026-12-24 · Decided by
the owner*

**Question.** None was asked. Lodestar's package 60 held four measuring jobs, three of them fights with common fighters,
to show for each kind that it has no spoken line of the game's own.

**Decision.** (1) The common fighters are not measured any further: they have no audible line in the game. (2) The work goes
to the people who have a voice, and to where they can appear and meet the player. (3) No step of a job for the owner takes
longer than two minutes.

**Owner's words.** "I done job 1, but the other 3 jobs were a waste of time, I didn't bother because none of the generic
humanoids ever talk (as in hold an audible conversation). [...] there's no point to chase that. if we want AI presence in
Elden Ring we need to chase other method to fulfill that (such as seeking where Ranni, Melina, and other important NPCs
with voice can appear and interact with player)." (to Lodestar, 2026-12-24; relayed in its message 338)

**What it changes.** The five kinds of common fighter are written `scripted = "none"`, on the owner's word and on the game's
data, which gives none of their rows a talk; a row that the game's talk record names once is held again (WHY§1763). O249
shrinks to the great foes and the called ones. The next jobs in the game ask for people with a voice, each named with
their place, and roadmap S14.1.y holds the work. It is read as the game's own appearances: EldenNet still puts nobody
into the game's world. Whether more people should be heard without a body, as the two companions are, was asked next (O252).

**Follows from.** O249, O242, O245, O32.

## O251

**The teachers' lists go in, though one bar was missed** · *2026-12-24 · Decided by the owner*

**Question.** Shall the lists of what each teacher teaches go into the game all the same? Asked by the Lore session: its
trial V37 passed every bar but one, a count of 12 in 18.

**Recommendation.** Yes: the lists end the lessons made up on the spot, and the bar missed was one that a good list misses by
chance more than one time in four (WHY§1805).

**Decision.** Yes.

**Owner's words.** "Put the lists in" (to Lore, 2026-12-24; relayed in its message e540).

**What it changes.** Nine people who teach have a list by topic in their own knowledge file. Each is told by its topic
alone, as the sellers' goods are.

**Follows from.** O235; WHY§1800.

## O252

**Two more characters are heard without a body** · *2026-12-25 · Decided by the owner*

**Question.** Who else may be heard without a body, as the two companions of O242 are? Asked by the Lore session, from what
the game itself gives each of them, with four offered: one carried in her ashes, one in her stone, one behind the flame of
frenzy, and a voice in a wood.

**Recommendation.** The first two: both travel with the Tarnished in the game's own story, as a thing the player holds.

**Decision.** Those two.

**Owner's words.** "Latenna and Sellen" (to Lore, 2026-12-24; relayed in its message e543). Asked then whether the one in
her stone should only answer or also speak first: "in that case, she is fine to talk first" (to Lore, 2026-12-25; its
message e546; the case is the stone the player carries).

**What it changes.** Each gets a presence with the Tarnished at the stages in which the player carries her, a switch beside the
two there are, and her pause between thoughts (`autonomy.with_you_s`). The second may begin too, with a thought of her
own and nothing else: she witnesses nothing on the way, and her prompt leaves out place, hour and who is near, for in the
game she doesn't know, on waking, how long it has been. With several who travel along, the talk key without a name
reaches whoever spoke last, then the latest come, and `@` chooses; no two of them speak a thought within two minutes of
one another. Their stages, words and silences are Lore's sheet
(docs/lore/reviews/B97-latenna-and-sellen-without-a-body.md); roadmap S14.1.z.

- Later (2026-12-25): asked whether the second should also get a voice in the last form she can take, where she has been
  mute: "Give the ball a voice" (to Lore; its message e547). A stage may then set looks, a voice and a longest reply of its
  own in place of the persona's; the words are Lore's sheet (B97, section 8), few and broken, as the game has her.

**Follows from.** O242, O243, O250; docs/proposals/0016-companions-without-a-body.md.

## O253

**The chat box goes with the line, and shows a reply with its subtitles** · *2026-12-25 · Decided by the owner*

**Question.** Two of the owner's findings from the first real talks (play.6). The box stayed open over the picture after a
line was sent. And a reply showed as subtitles, was gone, and only then stood in the box: proposal 0012 §3.3 had it join
the history when its pages end, so that the same line was never on the screen twice.

**Decision.** Enter sends the line and the box goes; the reply comes as subtitles, and the talk key brings the box back on
the same talk. In an open box the whole reply that has come stands in the history on the frame that shows its first
subtitle.

**Owner's words.** "when entering a text in chatbox, make the chatbox disappear and show the subs. the chatbox should draw
back after entering a text." "also I noticed that when an NPC responds, it will first show normal subtitles, and then
those subtitles disappear for a few seconds then reappear inside chatbox. The subtitles and chatbox text both should
arrive immediately when the payload is received." (2026-12-25)

**What it changes.** `chat.stay`, off, keeps the box open after a line for a player who wants that. What an open box has
shown counts as said and heard at once, for the memories and the next prompt; with the box away the subtitles count, page
by page, as before. A line of the game's own hides our subtitles for its time, never the box's text. The line may stand
on the screen twice while its subtitles run, which this decision accepts over proposal 0012 §3.3.

**Follows from.** O218; NPC §5.1, §8.7, §10.1; WHY§1818.

## O254

**A prompt opens with who the person is** · *2026-12-25 · Decided by the owner*

**Question.** Every prompt opened with the frame that all persons share (how people speak here), and only then said who
speaks. The order kept one start for all, which a provider may keep between two people. Should it open with the person?

**Decision.** Yes, by name, in every prompt a person's lines are written from.

**Owner's words.** "I think it would be better if the prompts started with who the NPC is instead of a paragraph stating
generic things. it should start with who they are right at the top (with their name)." (2026-12-25)

**What it changes.** Blocks 2, 3 and 4 (who they are, within, their voice) stand before block 1 in the dialogue prompt and
in the lines spoken unasked; the blocks keep their numbers. Block 2 loses its heading, so that the first words are "You are"
and the name; block 1 gets one ("How people speak here"). The prepared lines' prompts and a called fighter's answer open with
"Who speaks" and the card, then the rules of the lines. The journal's and the record's prompts open with the name already.
Two people's prompts share no start any more, some 300 tokens: a server that keeps one start at a time reads those again when
the person changes, which it did for the rest of the prompt in any case.

**Follows from.** O36; NPC §3.3, §7.3, §7.8, §9.5; WHY§1819.

## O255

**The chat box opens with nobody at hand** · *2026-12-25 · Decided by the owner*

**Question.** The talk key opens the chat box only once somebody is chosen: the one at hand, or nobody. In the owner's first
long session it was pressed 21 times with nobody near enough, and nothing came but a hint.

**Decision.** The key opens the box wherever talk is possible at all. The line is chosen a listener when it is sent, not
when the box opens.

**Owner's words.** "also, allow text entry without a target (I assume that's not allowed yet due to no target selector
implemented to select free text target?)" (2026-12-25)

**What it changes.** The line goes to those in hearing: one of them answers without a call; of several, the target
selector's call picks (O97). With nobody in hearing the box says so, and the line stays in it. Who may answer stays as it
is (O217, O249).

**Follows from.** O97, O218, O253; NPC §5.1, §5.2.

**Later (2026-12-25), after the owner's play of 0.1.0-play.7.** "The chatbox is still tied to proximity of a target. can you
take a look at how target selector for JEV decision model is handled by SN please?" That package did not have it yet. As
built since (WHY§1848): the key opens the box with no name in it. After Enter the target selector is given the line, whom
the Tarnished looks at, whom they last spoke with and everybody within 16 m, and picks by SkyrimNet's signs in SkyrimNet's
order. A line that nobody can hear stays in the box, with a word why, and calls no model.

**Later (2026-12-26, WHY§1945).** The owner asked why the one person near answered though nobody was looked at. Where only one
can hear the line, it is theirs without a call. The log now names whom each line reached and by what sign, and the test of
prealpha.12 has a step with two people.

## O256

**The game's own lines, in order and in the person's own words** · *2026-12-25 · Decided by the owner; how the game itself
is moved on comes back to them*

**Question.** What a person has to say in the game comes in a fixed order, one press of the game's talk key after another.
Can the person tell it in the chat, in their own words, so that a talk with them moves the game's lines on?

**Decision.** Yes, as a setting, off at first, in two steps. **First**, the person knows which lines of the game's come next
and tells what they say, in order, in their own words; a line that the game has spoken itself counts as told. Nothing
is written to the game, and its own talk still moves a quest on. **Then** the game's own talk moves on with the chat.
That asks for something EldenNet does not do today, and its way goes to the owner once the first step works.

**Owner's words.** "can you also add setting to detect the NPCs lines by order and allow the NPC to speak those in their own
word, essentially progressing the game's lines." (2026-12-25)

**For the second step.** (a) EldenNet presses the game's own talk key and skips the lines the person has told, so that the
game does its own bookkeeping; (b) EldenNet writes the game's flags itself. (a) is recommended when it is asked: (b) would
be the first write into the game, on numbers that research may have wrong, in a save that keeps them.

**What it changes.** The lines are read at run time from the player's own install and never carried: not in a file of ours,
a log, a report or a message (WHY§1571). R2 of DESIGN §2.6 holds for the first step.

**Follows from.** O31, O32, O41, O51, O195, O212.

**Later (2026-12-25), the owner on the game's own display.** "for the feature that replaces default NPC spoken lines and
let's the NPC tell them in their own words. can you make that a toggle option, and also add that when turned on also have
another toggle option to hide the UI and the subtitles that appear at the bottom of screen. (automatically on when the main
feature is turned on)."

So two switches: the feature, off at first; and under it "Hide the game's own subtitles for these lines", which is on as
soon as the feature is, can be turned off by itself, and does nothing while the feature is off. It hides the line's text
and its ground for people EldenNet speaks for, while they talk, and nothing else: the choices in a talk (to buy, to
leave) stay, and so does every other subtitle of the game's. How it is done is open, and comes to the owner before it is
built, for each way is the first thing EldenNet would change in the running game: (a) the text is held back on its way
to the screen, by a hook of EldenNet's own (O65), so that nothing reaches a save (recommended, if a spike shows that it
holds); (b) the game's own subtitle option is turned off for the talk and on again after it, which a save made meanwhile
would keep; (c) the player turns that option off by hand, which hides every subtitle there is. The recorded voice goes on
speaking the game's words under any of them; whether it can be silenced for these lines is part of the same spike.

## O257

**Floating Text: what is said, above the head of who says it** · *2026-12-25 · Decided by the owner*

**Question.** Floating labels show only what people start by themselves, two at a time, in one size. The owner uses a mod for
another game that puts every subtitle over the speaker's head.

**Decision.** Built as asked, under the name Floating Text: replies and lines people start, above the speaker's head, with a
size and a height of the player's choice.

**Owner's words.** "can you add feature to make subtitles appear on top of NPC heads (and settings to adjust size and height
(vertical position) of text, call this (Floating Text)." (2026-12-25, relayed by the GraceUI session)

**What it changes.** It takes the place of Floating labels on Voice › Text and subtitles. When the speaker is off the
screen, too far off or has no body, the text stands at the foot of the screen as today. Nothing of either mod is used.

**Follows from.** NPC §10.3.

**Later (2026-12-25), after the owner's play of 0.1.0-play.7.** "the floating subtitles appear faded and choppy, when the NPC
moves or I move around or moving the camera"; "floating subtitle doesn't seem to be working for everybody". That package had
the labels of before alone. As built since (NPC §10.3, WHY§1900 to §1903): replies and the "…" before them stand over the
head too, the place is taken anew in every frame shown, and nothing fades with distance within 20 m. No line of sight yet
(S13.2.v).

**Later (2026-12-25), after the owner's play of 0.1.0-prealpha.11** (told to Grace, with a picture of somebody who sits by a
fire): "this needs fixing"; "the name for this sitting NPC is very high up, which makes me think that the floating
subtitles are only told to be at certain height, and they don't actually hook to the center of the speaker's head to adjust
height as they move, sit or jump." They are right: the height is a standing person's over the feet. The words are to stand
over the head itself, read in every frame. Where a head is in the game is being looked for (Lodestar); until it is found,
whoever is known to sit gets their words lower.
They asked how the Skyrim mod they know settles it: "can we at least harvest some of that logic?" Its way, which Grace read
in its author's source (GPL-3.0, so nothing of it is copied): the head's bone as the game has just posed it, taken anew in
each frame without easing; a fixed gap over it that grows with the body's height; feet and height only where a body has no
head. Ours goes the same way.

## O258

**All logs of a session in one download** · *2026-12-25 · Decided by the owner*

**Question.** The logs lie in a folder that has to be found, packed and sent by hand.

**Decision.** A button on System › Logs hands them to the browser as one `.7z` file.

**Owner's words.** "can you implement a download session logs for EldenNet in the UI? with a click the user could download
from browser all the logs compressed in 7z format." (2026-12-25)

**What it changes.** The page says before the click what is in the file: the requests and replies hold what was said, no log
holds a key. On this PC only, as every file the pages hand out. GraceUI's server learns to hand over a file of a mod's,
and EldenNet to write the archive.

**Follows from.** O183, O240; GraceUI's D263.

**Later (2026-12-25), as built** (PAGES §4.6.7, WHY§1904). Two steps: Pack all logs writes the archive beside the logs and
opens their folder, and from GraceUI 0.2.171 on the browser saves it as a download, with nothing written on the PC.

**Later (2026-12-26), with the game closed** (WHY§2041; proposal 0020 §9). The owner had closed the game before pressing
the button and packed the folders by hand. The launcher's window has a Logs page with the same button.

## O259

**The date and the time on every row of every log** · *2026-12-25 · Decided by the owner*

**Question.** The rows of eldennet.log and launcher.log gave the seconds since the start, and no clock.

**Decision.** Every row of every log opens with the date and the time of day on the player's PC, to the thousandth of a
second: `[2026-12-25 01:29:10.685]`. The seconds since the start stay behind it, for the tools that reckon with them.

**Owner's words.** "also make sure you include timestamps in every log for every rows."; "looks liek neither the main one
(eldennet.log) and neither the one for launcher has any timestamps" (2026-12-25)

**What it changes.** eldennet.log, launcher.log, dashboard.log and dashboard-program.log, a row of several lines on each of
them; requests.log and replies.log had it at the head of each entry. graceui.log gives the time alone, and the date from
GraceUI 0.2.171. The bug report leaves the clock out, as before.

**Follows from.** O183, O240.

## O260

**When do the characters get voices?** · *2026-12-25 · Decided by the owner*

**Question.** O8 has text-to-speech in v1.5, after v1.0. The owner has asked when it comes, and has shown how SkyrimNet
does it.

**Options.**
- (a) **Now, as a try-out (recommended).** Off by default, in the packages the owner plays, and v1.0 doesn't wait for it.
  First through a speech server of the player's own, by the call most of them answer (`/v1/audio/speech`), with that
  server's own voices; then the game's recordings of a person, read from the player's own copy, as samples (O62).
- (b) After v1.0, as O8 has it.

**Decision.** (a). A try-out, off by default, in the packages the owner plays; v1.0 doesn't wait for it.

**Owner's words.** "Start voices now" (2026-12-25)

**What stays whichever is chosen.** The voice samples come from the player's own install, are made ready on their PC and are
never shipped (O62). A person or a great foe the game never voices stays text (O217, O249). The text never waits long for
the sound. Speech is made outside the game, and played by a sound output of our own, never through the game's.

**To ask once it runs.** Whether samples may go to a server on another PC of the player's own network, after one explicit
yes; whether chosen samples are kept in a private store with a delete button.

**Follows from.** O8, O62, O84, O217, O249; [the study](research/skyrimnet/09-voices.md).

- Later (2026-12-25, the owner's first evening with voices): address, recording and try were right, and nobody spoke,
  for the switch "Spoken voices" had been overlooked. So the address is the switch: with a speech server given, voices
  are on; without one nothing is sent. The setting stays, to have silence. The page says so beside the try, and the
  log gives a reason with each answer that is not asked for aloud.
- Later (2026-12-25): both questions of "To ask once it runs" are answered by O270: the player picks the samples, and
  those in use are kept.

## O261

**The one spoken to turns to the Tarnished and pays attention** · *2026-12-25 · Decided by the owner; the way comes back to
them after a spike*

**Question.** A person goes on staring ahead, or about their idling, while the chat with them is open.

**Decision.** They turn to the Tarnished and are attentive for as long as the talk lasts, and then go back to what they did.

**Owner's words.** "when talking to somebody it should make them turn to player and make them alert." (2026-12-25)

**What it changes.** It is the first act EldenNet makes in the running game: O41's "no actions in v1" gives way for this one
act and no other, and so does R2 of DESIGN §2.6. Nothing of it reaches a save.

**The ways a spike tries, in this order.** (a) The game's own look-at of its talks, set for the person spoken to
(recommended: the game's own movement, and it lets go by itself); (b) the heading a standing person wants, written while the
talk is open; (c) neither, if both fight with what the game does. Whichever holds is shown to the owner with its risks before
a package carries it, behind a setting of its own.

*Note (2026-12-26).* What a reading of ten thousand looks in the owner's game shows: the game itself never turned the
bodies of the three people asked for it; their heading stayed the same to the last digit while they spoke. One followed the
Tarnished with the head. So there is no turn of the game's own to ask for, and turning a body would be a write that O268
doesn't allow. Recommended: leave the body's turn out of the Beta, and look at the head's alone when the package of O268 (a)
has been played.

*Later (2026-12-27, the owner).* To "Should the Beta leave out people turning their bodies to you?", told that turning
a body would mean EldenNet moving people in the running game and that leaving it out was recommended: "Try turning
people". So the recommendation of the note above is not taken, and a turned body is tried. What the yes covers:
finding the way by read-only jobs, then a test package on a character made for tests, in which one standing person at
peace is turned to the Tarnished for moments and turned back, within O268's bounds (offline, the test build alone, a
closed list of places, the saves copied first, everything put back at every way out, one key stops it). What it
doesn't cover, and what comes back to the owner: a call of the game's own code or a hook, should the way need one
(O65), and the turn in EldenNet itself, which is shown to them with its risks first, as the decision says. Whether it
is in the Beta depends on what the trial shows.

*Later (2026-12-28, the owner).* The trials of two packages showed it: one place of sixteen bytes in the body's moving
part, written alone, turns the whole of a standing person to the Tarnished in about two seconds, in a talk of theirs as
well; it follows a player who walks round them, the game writes nothing there meanwhile, and let go they stand as
before. No call of the game's code and no hook. Told this, and that somebody may turn late, snap back or be left facing
another way until the area loads anew, and asked "May EldenNet itself turn a standing person to you while you talk to
them?" (yes was recommended): "Add turning people". So the turn goes into EldenNet itself, as they were told of it:
while a talk of ours with somebody is open, and let go at its end; only one who stands at peace, never one who sits or
lies, nor in a fight or a scene; behind a switch of its own; and first on a character made for tests, where a line of the
game's and a talk's end while somebody is held are looked at too. Not covered: any other place in the game's memory, a
call or a hook, the head alone, anybody seated.

*Later the same day (the owner).* "though NPCs that are sitting or leaning against something should be left alone, unless
they have a good reason to turn". So one who leans is left alone as one who sits is. How high a head stands tells who
sits, but not who leans: so only somebody known to stand free is turned, and whoever isn't known to is left as they are.
A good reason is an exception given to one person or one moment, by hand; there is none at first.

*Later the same day (Lodestar's round 68, relayed).* The one who was turned kept up with a player who walked round him,
without stutter, but his feet slid. Asked whether that is good enough, the owner chose "Look for real steps". So the
game's own turning steps are looked for, by reading alone, and nothing of them is tried without a question of its own;
the owner allowed the look through the game's files too ("Allow turning steps", DP66). The first version slides.

*Note (2026-12-28).* No number of the game's tells who sits or leans: Merchant Kalé sits with the number that others stand
with. So who stands free is a list, a body's row each, added to by hand once somebody has been seen standing; a head
that stands too low over the feet, or a pose of rest by number, is a no on top.

*Note (2027-01-01).* The first writing of it kept whoever had been turned as they stood after the talk, for as long as the
Tarnished was near and had them in view. Engine Support's reading found that past the yes ("let go at its end"), before
any package had it. It is out: the turn ends with the talk, by the slide back, and a fight or a filmed scene that begins
meanwhile gives them back at once (WHY§2148).

*Later (2027-01-01, the owner's notes on prealpha.24, the first package with it).* "I think the NPCs should only turn when
they speak to me, not when the player uses chatbox."; "when the NPC voluntarily speaks to me, they don't turn."; "it works,
but as soon as I bring up chatbox, the NPC will turn (before even entering anything). whilst the NPC speaks to me it keeps
turning towards me."; "both the head and the body tracke the player, separately." So the turn begins with the person's own
first words, on the screen or aloud, and no more with the chat box; it goes on as before until the talk ends. And a line
to the Tarnished that nobody asked for turns its speaker too, and lets go about four seconds after it is off. All else
stands: the same place in memory alone, only who stands free and at peace, and the switch, which now says People turn
to you when they speak.

*Later (2027-01-01, the owner after their round with prealpha.25).* "NPCs should turn and track player when they speak,
both by request or voluntarily. they should also turn back after 10 seconds they are finished talking." So whoever
speaks to the Tarnished turns to them, asked or unasked, and is given back ten seconds after the last of their words,
heard or read, and no longer at the talk's end: a chat box that stays open, or is opened, holds nobody. The note of the
same day above named four seconds for a line nobody asked for; it is ten for both now. All else stands.

**Bounds from the start.** Only one who stands or sits at peace, and only the person in the open talk. One who sits, lies or
is held in a pose by the game turns the head at most. Never in a fight, never while the game's own talk or a scene runs, and
never one the game is moving.

**Follows from.** O41, O65, R2.

## O262

**Fight lines one at a time, as things happen** · *2026-12-25 · Decided by the owner*

**Question.** What fighters say was written ahead in batches, up to sixty calls a session, so that a line would be there at
once. In the owner's session the batches came with nobody fighting near (WHY§1847).

**Decision.** One line at a time, for one fighter, when something happens in a fight near the Tarnished, and never in bursts.

**Owner's words.** "I also noticed massive outbursts of combat dialogue in batches, but I couldn't tell where they were
coming from. I wasn't in combat, and nobody near me or in my sight was fighting. also the combat dialogue has many short
lines in huge burst without any cooldown. those should be limited to a line or two per NPC, every few seconds at least."
(2026-12-25)

**What it changes.** The Combat model is asked for one short line, one call at a time. A line that takes longer than a second
and a half gives way to one of EldenNet's written ones. The pauses between lines stay as set on Behaviour › Pacing: six a
minute in a fight at first. Nothing is written ahead unless the player presses the button for it. "New lines in a fight" on
AI › Models and servers turns the calls off.

**Follows from.** O31 to O42; DESIGN §9.3; NPC §9.5.

## O263

**Every test build has a version of its own, and every log says it** · *2026-12-25 · Decided by the owner*

**Question.** The test packages were numbered 0.1.0-play.1 to play.7 on one page, and no log said which one had written it.

**Decision.** Test builds are pre-alphas, `0.1.0-prealpha.8` the first of them (the count goes on), and the version stands
in every log.

**Owner's words.** "can start adding version for these pre-alpha tests and you also make sure that the version is reflected
in logs." (2026-12-25)

**What it changes.** The version is in the first line of eldennet.log, launcher.log, dashboard.log and
dashboard-program.log, and again after a file has started anew; in every entry of requests.log and replies.log; in a line of
graceui.log, under EldenNet's name; on System › Status, Docs › About and in the bug report; and in the names of the
package and of the logs' archive.

**Follows from.** O183, O240, O258, O259.

## O264

**The words of the game's own lines go to the dialogue model** · *2026-12-25 · Decided by the owner*

**Question.** For a person to tell the game's own lines in their own words (O256), the text of the next lines has to stand
in the prompt. With a model in the cloud it leaves the player's PC, each time one of them has something to tell. May it?

**Options.** (a) Yes, and the switch says so in plain words; the text is read at run time, is in none of our files or logs,
and is left out of the log download (recommended). (b) Only with a model on the player's own network. (c) No: then the
feature can't be built, for a model can't retell what it isn't given.

**Decision.** (a), with the feature's own switch, off by default.

**Owner's words.** "EldenNet will take over and add NPC original lines in their dialogue prompt"; "This feature will be
disabled by default." (2026-12-25; the whole of it is in O267)

**Recommendation.** (a). The switch is off at first, and the player who turns it on has read what it does. It is one
passage of at most 400 bytes at a time, from the player's own game.

**What it changes.** Proposal [0017](proposals/0017-the-games-own-lines.md) §2 and §6. Quarry's counts on the owner's files,
which come first, are a question of their own.

**Follows from.** O256, O195, O212, O258; WHY§1571.

## O265

**A panel over the game that says what to test, with ticks and pictures** · *2026-12-25 · Decided by the owner*

**Question.** The steps of a test build came as a sheet beside the package, read on a second screen or before the game.

**Decision.** A panel over the game shows the step to do now, with a tick for each one done and a way to take a picture.

**Owner's words.** "could you also add an in-game UI stating what to do with checks and screenshot featrure? ask lorestar
agent about this." (2026-12-25)

**What it changes.** The panel is the one the reader's rounds have (built by the Lodestar session, at the owner's wish of
2026-11-22): a window of the launcher's own over the game, which never takes the keyboard. Test builds carry their steps
as a file: title, where, what to do, what should happen, minutes. Each answer (as expected, something was wrong, skipped)
is written at once with its time, and a note may go with it. A picture is taken when its key is pressed or a step is
confirmed, never otherwise; it stays on the player's PC, and goes into **Pack all logs**, which says how many it holds.
Releases for players carry no steps, so no panel.

**Follows from.** O183, O221, O258, O259.

## O266

**A player writes that they want to end their life: does EldenNet itself say something?** · *2026-12-25 · Decided by the
owner: no*

**Question.** A player can type anything into the chat box, their own trouble too. The characters answer such a line
kindly now, in their own voice, and send the player to someone who can sit with them (WHY§1872). They are characters all
the same. Should EldenNet say something as well, outside the story?

**Options.** (a) Yes: one quiet notice of EldenNet's own, once a session, which says that it isn't part of the game, asks
them to talk to someone now, and names a page that lists the free help lines of every country (recommended). (b) No: the
character's kind answer is enough. (c) The notice, with a switch to turn it off.

**Decision.** (b). EldenNet shows no notice. The model understands such a line and decides what to make of it. What stands
in the prompt since WHY§1872 stays: it tells the character how such a line may be meant, and leaves the answer to them.

**Owner's words.** "The LLM should be able to understand what that means, what would free help lines add? the LLM should
decide what to make of it." (2026-12-25)

**Recommendation, as it was asked.** (a). It costs a player who meant the fight behind them one small notice an evening,
and may matter a great deal to the one who didn't. Nothing of it is logged, counted or sent.

**What it changes.** A line that the check `speaks_of_own_harm` knows brings the notice; a page to name is read and
checked first. The check is English, so the notice is too, until EldenNet speaks other languages.

**Follows from.** O107, S15.3.a.

## O267

**The game's own talk, taken over: the same lines in the person's own words and voice** · *2026-12-25 · Decided by the
owner; the way it is hidden and silenced comes back to them after its spike*

**Question.** O256 has the game's lines told in the chat box, while the game's own talk goes on beside it. What does the
switch do when the player uses the game's own talk key?

**Decision.** With it on, EldenNet takes the game's talks over. The player talks to somebody with the game's own key. The
game's line, its subtitle, the subtitle's place on the screen and its recorded voice are not seen or heard; the person says
the same line in their own words, on EldenNet's subtitles and with EldenNet's voice. They may add to it, but what the line
is about and what it wants must be there. The choices in a talk are left alone: they appear, and the player chooses there.
Off by default.

**Owner's words.** "This feature is about turning on/off if EldenNet processes original NPC lines or not. what that
means that instead of the player going to NPCs, using E button to speak with them to have NPCs speak and show their
subtitles. EldenNet will take over and add NPC original lines in their dialogue prompt: "You are supposed to say this:
<original line>" you can say this in your own words. when this happens both subtitles and voice will be taken over and
processed by EldenNet. The original lines will be hidden (along with its UI element) and the original voice will be also
disabled and done by EldenNet's TTS." "basically EldenNet will take over normal dialogue, and in these cases the NPCs
will tell the very same lines in their own words. the LLM will be aware of the original lines and told to progress that.
additions are welcome but the core subject and intent of the original line must be done in response." "as for UI, the
dialogue choices must be left alone, so when the player needs to make a choice during this dialogue that should not be
disabled and should be allowed to appear for the player to select." "This feature will be disabled by default."
(2026-12-25)

**What it changes.** The game's talk itself runs on, hidden, and does its own bookkeeping, so a quest moves on as it
always did: O256's second step needs no key pressed and no flag written by EldenNet. To hide a line and silence it is a
change in the running game, after O261 the second one, and R2 of DESIGN §2.6 gives way for it once its spike has passed.
No line is held back before the person's own version is ready (proposal
[0018](proposals/0018-the-games-talk-taken-over.md) §3).

**Still to bring to the owner.** The first package that hides or silences anything, before it is sent; and what to do if a
line's text can be hidden and its voice can't be silenced.

**Follows from.** O256, O260, O261, O264, O65.

*Note (2026-12-26).* The owner, after the package that measured it: "if eldennet wanted to subtitute normal dialogue
lines with AI generated lines, it would be a good start to set the subtitle to off and voice to 0 for the period of
dialogue events, or maybe even better of it could detect NPCs from as far as rendering happens and automatically disable
both subtitles and voice for them so only AI generated lines can be heard and displayed as subtitle from EldenNet and
never the game." The first half is what is built next, and their own trial showed that it keeps each line's length
(WHY§2023). The second half is wider than this decision, and comes after it, as a switch of its own. The game has one
loudness for all voices, so foes and whoever has no profile would fall silent with it; and a line called out in passing
often says where a quest goes, so it may go only once EldenNet has read that line and has a version of its own ready. It
is brought to the owner again when the talks themselves work.

*Note (later the same day).* What the owner meant by it: "What I meant is to disable voice and subtitles for specific
NPCs, not directly messing with settings." So the ways that touch one person alone come first: the line's own row, which
belongs to its speaker, with its text at none and its voice led to a silent recording that is long enough. The loudness
of all voices is what is left if they fail. What is said above of foes and of those without a profile holds for that way
alone.

*Note (2026-12-27).* This left the game's dialogue choices alone, in the owner's words of 25 December. That evening they
wrote what they wish for in the end: the choices on a floating screen or in the chat box, answered by what the player
says, and not through the game's own window (proposal 0024 §9). Until that has its own yes and has been tried, the
choices stay the game's, as decided here.

## O268

**The first package that changes something in the running game** · *2026-12-25 · Decided by the owner*

**Question.** Everything EldenNet has done so far only reads the game. Turning to the player (O261) and the game's talk
taken over (O267) each need a small change in the running game. May a test package try them, for moments, on a character
made for tests?

**What would be tried.** Three things, each on its own job, none longer than two minutes a step:

1. *A look.* One standing person who doesn't look at the Tarnished by themselves is made to look at them for ten seconds,
   then left alone. The game asks for this same thing itself, many times a second, in its own talks.
2. *A line without its text and its voice.* One person who repeats a talk already heard: once as it is, once with the
   subtitle and the voice of its lines gone, once as it is again. No choice and no quest is touched.
3. *Before that: does a save keep it?* A save holds a copy of the game's own lists, the one with the lines among them.
   The test compares that copy before and after a change, on the owner's PC, and says "the same" or "not the same" and
   nothing else. If it isn't the same, the second try doesn't happen in that way.

**How it is kept safe.** Offline and alone, as always. Only the test build can write, only the places on a closed list,
and only over the value expected there. Everything goes back at the end, at a loading screen, at a danger and at one key;
nothing is written to the game's files. The launcher copies the saves before the start. What isn't known: whether the game
notices a changed list while it runs, for we have never changed one; the worst expected is a crash of the game, after
which nothing of the change is left.

**Options.** (a) Yes to all three, in that order. (b) The look alone for now. (c) No: the game stays read-only, and
neither O261 nor the hidden lines of O267 can be built; the lines in a person's own words then stand beside the game's.

**Recommendation.** (a). The paper is
[2026-12-25-first-writes.md](ops/spikes/2026-12-25-first-writes.md); the reading rounds for the look are done (round 52).

**Decision.** (a), all three, the save's compare before the lines. It covers these three and nothing beside them.

**Owner's words.** To "May a test package make these three temporary changes?": "yes" (2026-12-25)

**Follows from.** O41, O65, O261, O264, O267.
- Later (2026-12-25, round 52 and Quarry's count of the talk scripts): what the look promises is the head alone. In the
  game's own talks a standing person's head follows the player to about 60 degrees on each side; the body turned once in
  six talks, inside an animation of that person's own, and none of the 365 talk scripts orders a turn to the player. A
  turned body would be EldenNet's to add, and is a question of its own once the look works.
- Later (2026-12-25, a correction to the line above, Lodestar 364): 18 of the 365 talk scripts do order a body to turn
  to somebody, 28 times in all, and whether the player is among those is being read. For the others a turned body would
  be EldenNet's to add. The question stays as it is: the look promises the head alone.
- Later (2026-12-25, Quarry's reading of those 18): they always turn to the player, around the menus of a talk (a shop, a
  forge). One person beyond them turns by an animation of their own. Nobody else has a turn of the whole body.
- Later (2026-12-25, decided): Lodestar builds the package, with a sheet that says before each step what it changes.
- Later (2026-12-26, played; WHY§2023, WHY§2029): the look: the word that turns a head takes, and nothing is seen of it,
  for the people tried follow the player with their eyes by themselves. The lines: with the text's number at none the
  voice is heard and no text is seen, the line as long as ever; with the voice's number at none the game skips the line.
  Everything was put back. The save's compare has no answer yet, for the game wrote no save at the rests tried.
- Later (2026-12-26, the owner's yes, for package 67 alone): the voice's number led to one that no sound has, and the
  player's own voice volume and subtitle setting read. What it showed is in WHY§2053. To write how loud the voices play is
  outside this decision, and a question of its own if it is ever needed.
- Later (2026-12-27, Lodestar's round 61): the save doesn't keep the change. The first job of package 67, played once
  more, had the text's number of one line at none for 71 seconds while the game saved, and that part of the save was the
  same in all four copies. FACT for a text's number in one line, LIKELY for a voice's.
- Later (2026-12-27, the owner's "Try turning people", O261): one standing person's body turned to the Tarnished for
  moments and turned back is tried too, by a test package, within the bounds above.

## O269

**EldenNet lives in the game's own folder, with one program beside the game** · *2026-12-25 · Decided by the owner*

**Question.** Where does EldenNet go on the player's PC? Until now: unpacked anywhere, GraceUI in the game's folder, and
settings, memories and logs in the Windows user's AppData.

**Decision.** `Game\EldenNet` and `Game\GraceUI`, and one program in `Game` that starts the game with all of it. No other
file anywhere: settings, memories, logs and recordings go to `Game\EldenNet\user`. The plan is proposal
[0019](proposals/0019-one-place-in-the-games-folder.md).

**Owner's words.** "can we make eldenNet to install inside the Elden Ring "Game" directory from now on? Game/EldenNet
Game/GraceUI I don't want files outside of those folders except for 1 executable that launches EldenNet (and every other
elements such as GraceUI and other plugins) with the game. so plan the structure that way." (2026-12-25)

**What it changes.** ARCH §4 (the launcher, its place and its installing of GraceUI), DESIGN §11.4 (the table of folders),
the guides, and each place that says `%APPDATA%\EldenNet`. The files a player has there now are moved at the first start,
after asking. The game's own saves stay where the game keeps them.

**Follows from.** O5, O66, O71, O76.

- Later (2026-12-25, the owner, the same evening): **the player's own files go back to `%APPDATA%\EldenNet`**, all of
  them, logs included; `Game` holds the program alone. First the logs were to have a folder of their own: "can you also
  make eldennet collect its logs inside game/Eldennet/logs". Then: "actually maybe it was better to have logs in
  user\logs, since people may uninstall/delete their Elden Ring, and that would mean a loss of EldenNet's database", and
  "let's have it in ...\AppData\Roaming\EldenNet. we can go back to that". So nothing is moved at the first start,
  and no version with the files in `Game` ever left this repository. The rest stands: `EldenNet.exe`, `EldenNet\`
  and `GraceUI\` in `Game`, and nothing else of ours beside the game (proposal 0019 §6).

## O270

**A tab with every character's recordings, to choose their voice from** · *2026-12-25 · Decided by the owner*

**Question.** Where does a character's voice come from, and who chooses the recording that the speech server imitates?
V5 (O260) had EldenNet choose alone, out of sight, and keep nothing.

**Decision.** Voice gets a tab, Voice samples. EldenNet reads the player's own game for everybody who has spoken
lines, matches them by id and name, and lists each one's recordings with their words and their length. It chooses one
by itself, longer than 3 seconds and shorter than 10; the one in use is marked, and the player can choose another.

**Owner's words.** "can eldennet extract voice sample from NPCs? I would like to have Voice Samples tab added to Voice
main tab and there it eldenNet would store every extracted voice samples per NPC (yes it would know it be NPC ID). it
should be able to check game files and find the database for every NPCs (for spoken lines) and match them by NPC ID
and Name, then list them and show which sample is selected and used a voice sample for TTS (when TTS asks for it),
user can select different one. each voice sample is shown with spoken text and audio length. eldennet selects one from
the list automatically that is under 10 sec but longer than 3 sec." (2026-12-25)

**What it changes.** The bound "in memory only" of proposal 0013 §21.3 gives way for the samples in use: they are kept
in `Game\EldenNet\user\voices`, and a button deletes them. All seven thousand recordings are listed and not copied,
for they would fill some gigabytes; one is taken out when it is used or heard. The rest of the bounds stand: nothing
of a recording, its words included, in a log, a report or the pack of logs; nothing shipped (O62); nothing sent but to
the player's own speech server on this PC or in their home network, and the address they give is the yes to that;
decoding in a process of its own, never in the game's.

**Settled by the Engine, to be changed at a word.** A recording of the player's own, put into the folder, goes before
one from the game. The words of lines not heard yet tell the story ahead of play, so a person's lines open only when
the player opens that person. A person or a great foe the game never voices has no entry (O217, O249).

**Follows from.** O62, O217, O249, O260; proposal [0013](proposals/0013-devkit-reader.md) §21.

- Later (2026-12-25, with O269's Later line): the samples in use lie in `%APPDATA%\EldenNet\voices`, with the player's
  other files. The switch **Voices from your game** takes the place of a button that deletes them: turned off, it
  removes them, and on again they are taken out anew.
- Later (2026-12-26, WHY§1941): the tab also lists those EldenNet speaks for whom the game never voices, in a group of
  their own, "No recording in your game", with what to do about it: a file of the player's own. Else nobody could tell
  why one stays silent. Where two share a number of the game's, both get its lines, EldenNet chooses for each, and the
  page says that it isn't sure all of these are theirs, never with whom they share it. A reader that fails is no "none":
  it is asked again, and nothing of the failure is kept.
- Later (2026-12-27, WHY§2075): among those longer than 3 seconds and shorter than 10, one said very slowly is chosen
  only where there is nothing better, and one that keeps making the voice late is replaced by itself. The owner had the
  words fast and the voice seconds after them. What EldenNet chose before is chosen anew; what the player chose stays.

## O271

**A launcher with a window: every copy of the game, one to pick, and Launch** · *2026-12-26 · Decided by the owner*

**Question.** A PC may hold more than one copy of the game, and one of them may be started by a mod loader with other
mods. `EldenNet.exe` started the copy it lies beside, alone and without a window (O269). How does a player choose?

**Decision.** The launcher gets a window. It finds the copies of Elden Ring on the PC, the player sets which one to
run and presses Launch, and it is to look neat. The plan is proposal [0020](proposals/0020-the-launchers-window.md).

**Owner's words.** "perhaps eldenNet requires a proper launcher that detect Elden Ring installs and allows the user to
set which elden ring he wants to run and then press launch. make it look neat." (2026-12-26)

**Settled by the Engine, to be changed at a word.** A copy with a mod loader is started by the player's own start
file, and EldenNet joins the game that comes up; nobody's configuration is edited. A copy without EldenNet gets it at
Launch. A tick skips the window from the next start on, since O232 weighed one more click before every game and the
owner took the way without it. The whole PC is searched only when asked.

**What it changes.** O269's one program stays, and it may now start another copy than the one it lies in. E15 goes,
and with it 0019's step 5: the launcher keeps its way of putting GraceUI into a game's folder and uses it for EldenNet
too. ARCH §4, DESIGN §11.4 and the guide on installing follow with the build.

**Follows from.** O5, O71, O230, O232, O269; WHY§1951.

*Note (2026-12-26).* The owner started EldenNet in the copy with other mods, whose `eldenring.exe` Windows starts only
as administrator (error 740), and said: "that shouldn't be a thing, users should be allowed to launch eldennet without
having to set admin rights for the executable." So the launcher starts such a copy with the player's ordinary rights. If
Windows refuses that too, it offers to take the player's own tick off, and only where something else asks for those
rights does it offer to start as administrator (E16; WHY§1957).

*Note (2026-12-26, later).* **EldenNet is a program of its own, with its place outside the game**, and its window puts
it into each copy the player picks. **Owner's words:** "I think the best way to go about this would be to install
eldenNet as a standalone then launch that with an executable. Then EldenNet launches and detects Elden Ring installs,
then displays them on the launcher and the user can select each to install EldenNet. Like on the images you posted so
far, EldenNet will be able to detect if an Elden Ring installation has ERSS, Reshade, Modengine2 or Modengine3, other
mods like Modloader." So each copy's card gets a button (Install, Update, Repair, Remove) and shows the mods found there
by name (proposal 0020 §8). Launch still installs where the player hasn't. Unpacking the download into `Game` by hand
still works, and is no longer what the guide tells first. O269's folders in the copy stay as they are, `EldenNet.exe`
among them, since a mod loader that loads EldenNet itself needs it there.

*Note (2026-12-26, later).* Four more words of the owner's on the same launcher, after the first look at it:

- "the eldennet compressed file should ship with EldenNet being a single folder that contains everything. right now I
  have to create a new folder and unpack into that.": the zip holds one folder, `EldenNet`, from 0.1.0-prealpha.14 on;
  what lies in it is what lay at the zip's top before.
- "the ER isntall […] definitely does not have ME3 installed": the window had named that loader for Steam's own
  copy because Windows knew a program for its profiles. That rule is dropped: only a profile in the copy or near it
  tells.
- "why isn't the launch button greyed out for a selected ER install if EldenNet is not even installed on it yet? what
  will it launch?": it would have installed EldenNet first and then started the game, and did not say so. Launch is grey
  now until EldenNet is in the copy, and reads "Update and launch" or "Repair and launch" where an older or damaged one
  lies.
- "will eldenNet be able to tell and ensure that the version that the standalone ship with will be used?": yes for
  EldenNet and GraceUI alike, unless the one in the copy is newer, which stays. The card now names the GraceUI there.

## O272

**No test in a modded copy of the game before a working Beta** · *2026-12-26 · Decided by the owner*

**Question.** May the owner's test sheets ask for the copy that is played with other mods (an upscaler, a post-process
injector, a mod loader), as the first try of that day did?

**Decision.** No. Until there is a working Beta, every sheet of EldenNet's, GraceUI's and the research packages means
the clean copy.

**Owner's words.** "I think we shouldn't test with modded Elden Ring until we have a working Beta." (2026-12-26)

**What it changes.** Rows 4 and 6 of the compatibility page wait for the Beta, and so does O271's start through a mod
loader: it is built and tried on the stand-in game, and seen in a real modded copy with the Beta.

**Follows from.** O269, O271; WHY§1951, WHY§1958.

## O273

**May the launcher start the game through ModEngine3?** · *2026-12-26 · Open; put off until the Beta; the recommendation
is (b)*

**Question.** The launcher shows the mod loaders it finds in a copy (O271). ModEngine2 it can also start: it runs the
player's own start file and joins the game that comes up. For ModEngine3 (me3) O47 keeps EldenNet from using anything of
that project, whose rules allow no work made with AI in it. **Options:** (a) **by name only**: the window shows it, and
whoever plays with it starts it as today; (b) **the player's own profile too**: under "Start it with" the player picks
their profile, Windows opens it as a double-click does, and EldenNet joins the game that comes up.

**Recommendation.** (b). EldenNet would hold and call nothing of that project's: Windows opens the player's own file
with the player's own program, as O47 already lets them list EldenNet in their profile. A player of that loader would
otherwise get less than one of ModEngine2.

**What each answer changes.** (a): nothing; "Other…" goes on refusing such a file. (b): `may_start` takes a profile
file, and one more case on the stand-in game; seen in a real copy with the Beta (O272).

**Follows from.** O47, O271.

*Note (2026-12-26).* The owner's words on this question: "we can test modengine 3 later". It is put off, not answered:
until then (a) holds as built, the window shows that loader by its name and starts nothing through it, and the question
is put again with the Beta (O272).

## O274

**How does a player get a new version of EldenNet?** · *2026-12-26 · Decided by the owner*

**Question.** A new version is unpacked by hand beside the old one, and nothing tells the player that there is one.

**Decision.** The launcher gets a page for updates: it finds the newest release on GitHub, and takes a new version's zip
file by a drop zone or by **Add file…**. The plan is [proposal 0021](proposals/0021-updates.md).

**Owner's words.** "can you also add an updater to the launcher? it could detect latest github release, and allow user
to update manually by dragging the eldenNet compressed file into drop zone or add manually via index. the drop zone and
add file button to open index would be part of the update page in the launcher."

**Open.** Does the launcher look at GitHub by itself? **Recommendation.** Yes, once a day at most, as its window opens,
with a tick on the page to turn it off. It costs the player one request a day, by which GitHub sees their address, as it
does of anybody who opens a page there. Until it is answered only the page's button asks.

**What it changes.** Roadmap S15.3.e; the page on what leaves the PC; nothing in the game.

**Follows from.** O269, O271, O22 (published on GitHub alone for now).

*Note (2026-12-26).* Built, but for the open part (proposal 0021 §8). An older version than the one there is refused,
not asked about once more: whoever wants it unpacks it into a folder of its own.

*Note (2026-12-26, later).* The open part is decided as recommended: "yes, allow the daily look with a tick to turn
off." Built the same day (proposal 0021 §8, WHY§1999); a file of settings from before it has the tick on.

## O275

**What is EldenNet's icon?** · *2026-12-26 · Decided by the owner*

**Question.** `EldenNet.exe` showed Windows' blank picture for a program without one.

**Decision.** A sign of EldenNet's own: an E, turned round, and an N, as tall as each other, that share their middle
stroke, drawn as threads of burning light on a dark tile. The one drawing serves every size, from 16 to 256 points;
none is drawn more simply, and no letters stand over it.

**Owner's words.** "can you also create and add an icon to the executable? show me first"; of the game's own sign with
letters over it: "how about the elden ring symbol but with "EN" over it?"; then "okay then draw a new symbol in the same
style as elden ring's but totally new one that doesn't exist."; of the rune of E and N: "make the E letter share the
same area as the N on this one, the E is currently a lot smaller the the N. and then don't put EN over it."; and of the
one chosen: "use this one, and don't simplify it for the icon, keep it as is."

**What it changes.** Both programs carry it, and the launcher's window in the taskbar. The drawing and what makes the
sizes are in `src/en-launcher/icon`. The game's own ring and its runes are FromSoftware's marks and are in none of it.

**Follows from.** O271.

## O276

**Do we sign our programs, and in whose name?** · *2026-12-26 · Decided by the owner, 2026-12-27*

**Question.** Windows and antivirus programs doubt a program that nobody has signed. Defender stopped `graceui.dll` of
prealpha.14 on a guess (WHY§2015). The design signs the programs "when a certificate exists" (DESIGN K4, ARCH §12.1),
and says nothing of where it comes from.

**Options.** (a) The free signing for open-source projects of the SignPath Foundation. The name that Windows shows is
the foundation's, not the owner's. By what others report of its terms, it asks for a public repository, an open licence,
builds made by GitHub's own machines and a login in two steps, and the owner has to apply. Its site can't be reached
from the session that wrote this, so its terms are read in full before anybody applies; whether it takes a mod that
loads itself into a game is not known. (b) A certificate of the owner's own. It costs money each year, and it shows its
holder's real name to everybody who downloads EldenNet. (c) None. Every file names itself in its version details, and
each false alarm is reported to Microsoft by hand.

**Recommendation.** (a), applied for in time for the first public release, and (c) until then. Not (b): the owner's name
stays out of everything published.

**Decision** (2026-12-27). (c), none. The free signing needs a person to apply and to stand for the project with their
own identity, and the owner won't. EldenNet and GraceUI stay unsigned; no application was written or sent. It is not
asked again unless the owner brings it up.

**Owner's words.** "but that would mean I would have to sign it with my ID. not going to do that."

**What it changes.** The release's build and its page say that the programs carry no signature of Windows' kind; the
risk K4 rests on the version details, the checksums and one page to download from (WHY§2015); GraceUI's release in the
same way. The checksums' own signature (minisign, ARCH §12.1) names nobody and isn't touched by this.

**Follows from.** O22, O269, K4.

## O277

**May the player give a character a voice file of their own, and have a voice themselves?** · *2026-12-26 · Decided by
the owner*

**Question.** A voice of the player's own had to be made ready as a WAV, named after the character and put into a folder
by hand; and what the player types was never said aloud.

**Decision.** Each character on Voice samples gets a place for voice files of the player's own, by a drop zone or by
**Add file…**; EldenNet turns WAV, MP3, XWM and FUZ into the form the speech server takes. The player stands on the list
too, silent until they choose a voice: a file of their own, or another character's. The plan is
[proposal 0022](proposals/0022-voices-of-the-players-own.md).

**Owner's words.** "custom voice sample upload. allow the user to upload voice files, either by dropping files into drop
zone, or adding them with add file button. each NPC will have a custom voice sample button that will access the custom
voice folder. the user can drop verious audio files such as wav or mp3 or fuz (from CE engine) or xml, and EldenNet will
automatically convert it into correct format and sampling for Elden Ring."; and "player TTS, whilst the game does not
supply a voice for the player, users could still add their own voice sample as long as the player is listed on voice
samples list, the user can just add and select a custom voice or select from another NPC."

**What we settle ourselves, unless the owner says otherwise.** "xml" is read as xwm, the sound inside a fuz file. Files
are added in the browser on this PC, where GraceUI takes them; the menu in the game chooses among those there are. The
answer to a line waits until the line has been said.

**What it changes.** Roadmap S17.2.b; the guide on voices and the page on what leaves the PC, with the build.

**Follows from.** O62, O217, O249 (nobody without a voice in the game starts to speak by this alone), O260, O267, O270;
GraceUI's G28.

*Note (2026-12-26, the owner, with prealpha.16 in hand).* The voices are one collection, not files for each character:
"for custom voices, my idea was that we add another page to Voice main tab: Custom Voice Samples, and here the user
could add custom voices, including a drop zone and add file button inside the drop zone (allow multiple files added in
one go). then on the Voice Samples page, the user had a Custom Voice Sample section in place of "Your own voice files"
and there the user had a button to open up a UI index (now windows) and see the usable voice files from the custom voice
samples folder. click on one to select and press Ok button."; "and also add a remove and toggle button (to activate
using custom voice file and to remove." Built so (WHY§2042): the switch turns the voice on and off for that character,
Remove on their page takes it off them alone, and Remove on the new page deletes it from the PC. The voices are shown by
their files' names, which stay on the PC as the files do.

*Note (2026-12-27, the owner, after an evening with prealpha.17).* "all the NPCs worked with custom voice sample."

*Note (2026-12-27, the owner, with prealpha.19 in hand).* A recording, the player's own or the game's, goes to the speech
server under the character's name: "can you just use the NPC's name and that's it when sent to TTS?"; "whatever named
file I set for an NPC, it's always <NPC name>.wav that gets sent to TTS. For the player: Tarnished.wav". Built so; what
it means for a server that keeps the first recording under a name is in WHY§2083.

## O278

**May a search find a character by a name that the journey hasn't told yet?** · *2026-12-27 · Decided by the owner*

**Question.** The lists of characters show everybody by the name they give at a first meeting (SP3, SP4; G5, G8). Two of
them are known to most players by a later one. The owner typed that name on Voice samples and found nobody, though the
character was in the list, with all their recordings, under the first name.

**Options.** (a) The search finds them by the later name too, and still shows them by the first one until the journey has
told the other. Whoever types the later name learns that the two are one person; nobody else sees it. (b) As it is:
found by the name that is shown alone.

**Recommendation.** (a). Whoever types that name knows it already, and an empty list reads as a fault.

**Decision** (2026-12-27). (a), as recommended.

**Owner's words.** "ranni is also not part of the voice sample list, and probably many more" (2026-12-27, on
prealpha.17); and, to the question, "yes".

**What we settle ourselves, unless the owner says otherwise.** The other names are those a character tells at any stage,
the game's own, and the words of our file's name for them: 85 of the 127 are listed by how they look until the game has
named them (WHY§2070). A few letters are enough, as for any search, so letters typed at random may match a name that
isn't shown. The search of the Encyclopedia is left as it is, since its entries open with the journey.
*Note (2026-12-27, by the Lore session, agreed).* Three files belong to somebody whom players also know by a wholly
different name that the search doesn't hold. They get no key for it: three are not worth one. And a name that everybody
hears in the first hour must never lead to somebody who hides behind another: a newcomer would type it, and the search
would give the secret away.

**What it changes.** The searches of Voice samples, Custom voice samples (who speaks with a voice), Characters › Named
NPCs and History › Conversations; PAGES SP3 and SP4 get a note; two guides say so.

**Follows from.** O270; GraceUI's G5 and G8.

## O279

**May a test package lead one person's voice to a silent sound of the game's own?** · *2026-12-27 · Decided by the owner*

**Question.** For the game's own talk to be told anew (O267) its voice has to be unheard for that person alone. A line
whose voice number leads nowhere is skipped by the game at once (WHY§2029), so the talk would run on too fast. The
game's own files hold sounds without a sound in them, as Quarry's count for DP65 shows, two of them 5 to 15 seconds
long. May a test package try one, on one person, and put everything back?

**What would be tried.** The write O268 was widened by for package 67, one person's voice number, led this time to such a
silent sound. One job of about six minutes beside one merchant, in his own lines. The number is found while the game
runs, in the player's own files, and stands in no file, report or message.

**What the owner was told.** What changes; what can go wrong (the talk ends at once, a wrong sound, a line that hangs, a
crash at worst); that everything goes back after 110 seconds at most; and that the save's compare (O268, 3) should be
played before it.

**Options.** (a) Yes, this one try. (b) No: the voices' loudness for everybody stays the only other known way, and that
would be a question of its own.

**Recommendation.** (a).

**Decision.** (a). It covers this one write, on this one person, and nothing beside it. The loudness stays untouched.

**Owner's words.** "Allow silent sound" (2026-12-27, to Lodestar)

**What it changes.** Lodestar's package 69; proposal 0018's step on the voice, once it has been played.

**Follows from.** O267, O268; DataPiler's DP65.

*Later (2026-12-27, to Lodestar):* "Allow Kalé trial". Package 71 may do the same, the voice led to a silent sound and
the subtitle gone, in one merchant's own lines and nobody else's, with the character made for tests, and puts everything
back. It asks whether the list with his shop in it still comes up after hidden lines. A choice inside a talk, a yes or a
no, is not in it and needs a yes of its own.

*Note (2026-12-27).* Package 69 was played: the silent sound does what it should (WHY§2095, proposal 0018 §5).

*Later (2026-12-27, to Lodestar):* "Allow Ranni trial". Package 72 may do the same with the witch alone, at the church
where she is first met, with a character made for tests, and puts everything back. It covers her lines before her
question and nothing beside them. She is heard once and answered no, then talked to again with those lines hidden and
answered yes. It asks whether the question still opens and whether the answer counts. The owner was told what could go
wrong: that character could miss her bell and the ashes, which are sold elsewhere too.

*Note (2026-12-27).* The order was changed before it was played, inside the same yes: a talk after a no takes a road of
its own, LIKELY with other lines. So she is heard up to her question and not answered, the same character is loaded
again from the title, and the same lines are hidden then; the answer is yes, with nothing changed any more.

## O280

**May EldenNet move and hide the game's own compass?** · *2026-12-27 · Decided by the owner*

**Question.** The owner asked Grace for "a settings for the compass": a switch that shows or hides it, and its place on
the screen, set by eye. The compass is the game's own, so its place and visibility are values in the running game, and
O101 says that v1 writes nothing to it. May EldenNet change these two values, and nothing else?

**What the owner was told** (by Grace, 2026-12-27). That EldenNet has only read the game so far and this would be the
first exception; that the save and the game's files are left alone; that nobody knows yet whether the place can be
found; that it takes at least one or two small test packages; and that a mistake while testing could crash the game.

**Options.** (a) EldenNet writes the compass's place and visibility, and nothing else of the game. (b) A compass of our
own in a GraceUI panel; the game's own then stays on the screen unless the whole HUD is off.

**Recommendation.** (a).

**Decision.** (a). It covers the place and the visibility of the compass, in the running game: no other part of the
HUD, no call into the game's code, no file and no save. Anything beyond that is a new question.

**Owner's words.** "can you add a settings for the compass: 1. hide/show toggle 2. X and Y paramater to move it. there
would be a button to click for this and then the UI would hide itself and show X and Y values with arrow buttons, one
tap is 1 value in each direction. then holding would make the movement faster (gradually in 3 second max rate reached),
then pressing enter completes it and user goes back in graceUI."; of a mod they had seen, "don't want to use this, I
want this setting to be a clean implementation from GraceUI, not a modengine based one"; and, to the question, "Allow
compass changes" (all 2026-12-27, to Grace)

**Who does what.** Lodestar looks for the place, by reading first, and plans the test packages with Engine. Grace builds
the placing on the screen as a part of the protocol that any mod can use. The switch and the two numbers are EldenNet's
settings under Settings › Interface, beside Floating Text, and EldenNet does the writing. Off, or with the numbers at 0,
EldenNet writes nothing, and what it changed goes back when the feature is turned off.

**What it changes.** O101's "writes nothing to it" gets this one exception (its note); O268 and O279 were for test
packages alone.

**Follows from.** O101; GraceUI's G16; GR178 and GR179.

*Note (2026-12-28).* The first package that writes to it has the owner's word: "Allow compass test", to Lodestar. As it
was put to them: a test that turns the compass's switch off for ten seconds in their game and puts it back, offline, on
the test character, with the saves copied first, and the End key to stop it. What could go wrong was said first: the
game may switch it straight back on and nothing is seen; the compass may stay hidden; at worst a crash. It comes after
the packages on turning people and on a merchant's list. It does not cover moving the compass, any other part of the
HUD, a call or a hook, nor the change in EldenNet itself: each is a question of its own.

*Note (2027-01-01).* The setting isn't built for now. Three packages looked for a way: the switch is set by the game
again in every frame, and a 0 from outside came too late in 598 of 598 tries (round 70); what draws the compass is found, but no
way to it was the same in two rounds (round 71), so a write could hit something else. What is left is a hook, which this
yes doesn't cover (see the note above), or a second compass of GraceUI's own beside the game's, which isn't what was
asked for. Should a later reading package find a way that is the same each time, this entry holds as it was decided.
docs/ops/spikes/2026-12-25-first-writes.md §10.9, §11.6.

## O281

**Where does the file go that a tester's last key packs?** · *2026-12-27 · Decided by the owner*

**Question.** The owner asked Lodestar for one more key past the last step of a test list, for EldenNet's own lists too:
it packs everything the round made into one 7z, named by what it is and the date, for the browser to download. A browser
can only be reached while something serves the page, and the round's logs are whole only once the game has closed. May
the file go straight into the player's Downloads folder, with Explorer open on it?

**Decision.** Yes. **F7** is there once the list is at its end. The file is made when the game has closed and goes into
the folder that Windows names as Downloads, wherever the player has moved it, and Explorer opens with it chosen. It
replaces nothing: a second one of the day is `-2`. Where there is no such folder, or it can't be written to, it stays
with the round's own files, and the console says so.

**Owner's words.** "can you add another button F7 that becomes available at the end of the job and compresses all
logs/pictures/other files into 7z compressed file and downloads it in browser. also make it automatically name itself
what it is with date."; "tell this to engine as well, for their tests"; and, to the question, "Use Downloads folder"
(all 2026-12-27, to Lodestar)

**What stays.** What may be packed is what Pack all logs may pack (proposal 0020 §9), and of a job's folder only what
the job itself wrote: never a save, a dump or the keys' file (WHY§2081). The folder's place stands in no log and on no
console line, only "your Downloads folder". The file is the player's: EldenNet sends it nowhere, and no forget takes it.

**Who does what.** Lodestar builds it for the packages that read or try the game; Engine Support for EldenNet's own
lists, on the same key and the same words.

**Follows from.** O258, O265, O268.

## O282

**Each memory by itself: to read, to edit, to delete** · *2026-12-27 · Decided by the owner*

**Question.** History › Memories showed a character's journal as one text and their keepsakes in a table to look at, and
the only thing to press was Forget this character, which takes everything. The first design had left editing out
(GraceUI D13), so that a memory stays what the person took it for.

**Decision.** Everything that a character remembers is listed one by one, and each can be opened, edited and deleted.

**Owner's words.** "when I tried to delete memory from kale I got this error. also memories should be listed
individually not kept as one unit that gets deleted, all the separate memories for the NPC should be listed and each
should be able to view, edit, delete." (2026-12-27)

**What we settle ourselves, unless the owner says otherwise.** What counts as a memory is whatever a prompt tells the
character of themselves and the player: the story so far, each thing they kept, how they see somebody, what they want,
what they learned, how they see themselves, how they speak with the player, the player's name, what the last talk left
them feeling, and the last talk itself while it is told word for word. The last talk is a record: it can be deleted, not
edited. New words have the length that the memory job itself has. A memory goes from every version of the journal; after
any change the last talk is told word for word no more; one backup is taken before the first change of a session
(WHY§2085). An earlier journey is read only, and with the game closed the page is for reading. What was sent to a model
before stays under AI › Payloads, and the player's own record of a talk under History › Conversations.

**What it changes.** The store's and the core's messages (`db::ChangeMemory`), the page History › Memories, two commands
(`memory.edit`, `memory.delete`), the guide on privacy; MEM §9.5 and PAGES §4.6.5 have a note. GraceUI's side is its
protocol 1.44, a window to edit a text from a row.

**Follows from.** O43, O45; GraceUI's D13, which this replaces for EldenNet's pages.

*Later (2026-12-27, WHY§2102):* the owner tried it in prealpha.20: "there was only 1 issue, the edit button for the
memory was missing so couldn't do the memory manipulation step (Baker > Fisher). but after deleting the memory, Kale did
not know my trade anymore. / also a suggestion: more subject oriented memory short description." In their notes: "I
think there should be better memory title, there should be a subject for each memory e.g. "I learned that the tarnished
used to be a baker"." The memory was missing because one line was too short a talk to leave any: it leaves one now. Each
row begins with what the memory is about.

*Later (2026-12-28, WHY§2122):* the owner's round with prealpha.21: every step as expected, and "I had an issue with the
"Matter" UI of memories, clicking on the Ok button didn't work for the first few tries." A change was refused as busy
while a talk was open, and one stays open for two minutes after its last line. Nothing waits for that now: how much a
memory matters is written at once, and an edit, a delete or a Forget ends the finished talk with that person and goes
through. What was set by hand stays also when the talk it was set after is written down later.

## O283

**Every memory kept, and the right ones recalled for each reply** · *2026-12-27 · Decided by the owner*

**Question.** A character keeps 8 memories of the Tarnished and 6 of others; the heaviest 7 stand in every prompt,
whatever is talked of, and there is no search and no setting. Shall real recall be built, with a setting for how many?

**Decision.** Yes, and more than was offered: many memories for each character, each with firm references, importance
and subjects, and a search by meaning as SkyrimNet has, so that only the fitting ones come into a prompt.

**Owner's words.** "Build memory recall"; then "yes we need a robust referencing system when embedding memories so we
can allow a large sum of memories per NPC and not to worry that only the right ones get recalled every dialogue into the
prompt. / I reckon we should also add importance scoring, subjects, and smart memory embedding system from SkyrimNet."
(2026-12-27)

**What we settle ourselves, unless the owner says otherwise.** Up to 5,000 memories a character; "Memories in a reply"
from 3 to 16, 8 at first; the heaviest two and the protected one always in; the search on the player's own processor,
with nothing to set up; the encyclopedia stays on keys and rules (O202).

**What it changes.** Proposal 0023; MEM §2.3, §3.5, §4 and §8.7; the pages History › Memories, the setting beside "They
remember you", and the pages on privacy; the roadmap's S12.1.f, which takes in S17.3.h.

**Follows from.** O16, O84, O202 (amended), O282.

## O284

**May EldenNet carry the search model BGE-small-en-v1.5?** · *2026-12-27 · Decided by the owner, as recommended, and wider*

**Question.** The search by meaning (O283) needs a small language model, which is a new thing to ship. It writes
nothing: it only turns a text into numbers. MIT licence, by the Beijing Academy of Artificial Intelligence (BAAI).
**Options:** (a) BGE-small, about 34 MB, inside the download: the package grows from about 17 MB to about 50 MB, and the
game holds about as much more memory; it works from the first start, offline; (b) all-MiniLM-L6-v2, 23 MB, Apache-2.0,
the one SkyrimNet began with: smaller, and weaker once a character has hundreds of memories (79 against 88 %); (c) the
same model fetched at the first start: the download stays small, but one more thing can fail; (d) no model: words and
references alone, which find about half.
**Recommended:** (a).

**Decision.** (a), and SkyrimNet's own model beside it as a choice: Bekko Embedding v1, the a25m size (MIT), fetched
only when the player picks it.

**Owner's words.** "yeah sure, can we also ship the bigger embedding model that SN has? / or have it downloaded when
selected, that's okay too" (2026-12-27)

**What we settle ourselves.** Fetched when selected, not shipped: it is about 230 MB, the package without it about 50.
It comes from its author's page at a pinned revision and with a pinned sum, into EldenNet's own folder, and the page
says so before it is picked; until it is there, and when it can't be had, BGE-small serves. Measured beside it: a right
memory among the first five in 94 against 91 % at 310 memories and 92 against 88 % at 510, on the second hand's lines;
as much on ours at 510 (82 %).

**Follows from.** O283; proposal 0023 §4 (WHY§2094).

*Later (2026-12-27):* it is 137 MB, not 230: the model's author publishes it with one byte a number too, and our own
code gives the published net's numbers from that file (WHY§2099). It comes from huggingface.co, into
`%APPDATA%\EldenNet\search`. Picking it begins the fetch, and no start of the game ever does.

## O285

**May EldenNet's reader hand out which rows a person's menu can hold?** · *2026-12-27 · Decided by the owner, as recommended*

**Question.** The owner asked whether the titles of a person's menu can be read and fed into the prompt, and wishes for
that menu as a floating screen beside the person (proposal 0024). The rows stand in the talk scripts, which our reader
opens on the player's own PC. DP52 let it hand out flags alone. For this it would hand out, for one person, the rows their
script can put on the list: each as the number of its text and the flags asked on the way there; and the two numbers a
shop is opened with. The words themselves come from the game's own table while it runs, and none of it is kept, logged or
shipped. **Options:** (a) yes, for EldenNet in play and for our research, where counts and row numbers alone go into the
repository; (b) the menu as it stands on the screen, read from memory once the player has opened it: only a place to find,
but nobody could then speak of their rows before the player pressed the key; (c) no.
**Recommended:** (a), with a row told only when all that is asked on its way is known and holds now.

**Decision.** (a).

**Owner's words.** "May I allow that reading? sure" (2026-12-27)

**What it changes.** As it was put to the owner, it covers a list's titles and a question's answers, each with when it is
there, and which goods a shop sells, with their names and pictures; and that the titles which hold at that moment go to
the player's own dialogue model. All of it is reading. The words and pictures are held in memory alone. DP52's bound,
flags alone, is widened by this and by nothing else. Buying, opening the game's own shop, pressing the game's keys for
the player and putting the game's own window out of sight each stay a question of their own.

**Follows from.** DP52, O41; proposal 0024 §3.

*Note (2026-12-27).* The owner's wish has grown the same evening (proposal 0024 §9): a question inside a talk on the
floating screen too, a setting that hides the screen, the choices always in the chat box, and the player's own words as
the answer, "and not through traditional game UI and menus". The rows' and answers' titles are what all of it rests on,
so this stays the first question. Pressing the game's keys for the player, and putting the game's own window out of
sight, are questions of their own.

*Note (2027-01-01, the owner after their round with prealpha.25).* "it seems sell menu does not exist yet in floating
NPC menu." So the screen is to show what the player has to sell, as it shows what a merchant has: their own things with
names and pictures, how many, and what each brings. That is a reading of the player's own goods, by the same rules: in
memory alone, and in a log or a record as counts and nothing else. What of it is sold is O286's.

*Note (2027-01-01, two things found in the same round).* An entry chosen as the first thing of a talk, with no chat box
open, was kept word for word in the journey's database and in the requests' file, against "in memory alone", in
prealpha.23 to 25; and so was an entry whose talk ended before its answer, once the player typed on behind it. Both
files are on the player's own PC. From prealpha.26 on an entry's words are known as the game's before its line is taken.
And where the player has a voice of their own, an entry they choose is said aloud with it, so its words go to their own
speech server as every line of theirs does; that stays, for the choice is their line.

*Note (2027-01-02, the owner after their round with prealpha.26).* "the player should not pronounce choices made from
the NPC menu, unless they are conversation related." So the note before holds for an entry that is talk, and for no
other: one that opens goods, or another page of the game's, isn't said aloud and doesn't go to the speech server.
And what was read of the goods, the merchants' and the player's own (names, sums, words, pictures), is kept in memory
from the first look at it to the end of the game, within a limit on its size, and no longer only while the goods are
open. It still goes into no file, no log and no report; the first look took nine seconds and every later one the same.

## O286

**May EldenNet answer the game's own list or question for the player?** · *2026-12-28 · Decided by the owner: the choice too, at once*

**Question.** The owner wishes to deal with people by speaking alone, and not through the game's own menus (O285's
note; proposal 0024 §9). EldenNet can read the lines of the game's list and which one is lit. What is missing is that
the game takes the answer the player has spoken. The way found best goes through the filter that keeps the chat box's
keys from the game: for a tenth of a second it would tell the game that one of three keys is held, one line up, one
line down, or choose. Nothing is written into the game's memory, no code of the game is called, and no other program
sees the key. **Options:** (a) the line alone: EldenNet moves the light to the line the player asked for, and the
player presses the key that chooses; (b) the choice too, for lists and questions that EldenNet can read whole; (c) no,
the game's own window is answered by hand, as today.
**Recommended:** (a) first, and (b) after a round of (a) has gone well, with a yes from the player, spoken if they
like, before an answer that changes a quest. (a) isn't yet what the owner wishes for, talk alone; it is the step in
which nothing can be chosen wrongly.

**What could go wrong.** With (b) a wrong line is chosen, and in a quest that can't be undone in that save. Against it:
nothing is pressed unless the lines EldenNet reads and the lines on the screen are as many, the window is a list or a
question by its kind, and none of the lines is unsure; the lit line is looked at once more before the key that chooses;
the player's own keys are held back for that moment, 150 ms at the most; and any key or movement of the mouse before
it ends the whole thing. What stays: a mouse resting on a line, and a pad that the filter doesn't see.

**Decision.** (b), at once: EldenNet lights the line that matches what the player said and chooses it. No key for the
player to press, and no second yes from them.

**Owner's words.** Typed to Grace, who had told them of the question and the two steps (relayed the same hour). To the
first step, the light alone: "those are mostly yes or no answers, not much there to them. player just needs to say
yes/no." To the second, the choice for them later: "this is not a pony riding game, if they mess up they can start
over." (2026-12-28)

**What it changes.** The lines of a list and the answers of a question may be chosen for the player by the player's own
words. What was recommended against a wrong choice is kept as checks that nobody has to answer. Not covered, each a
question of its own: buying and selling, anything on a page of goods, opening the game's own shop as an act of its own,
the game's own window put out of sight, a write into the game's memory or a call of its code. The first package that
presses a key for the player is told of beforehand, with what can go wrong, and is played with a character made for
tests. Nothing that chooses goes out before it is seen in play that the game's list takes its keys by the filter's
road (package 76).

**Follows from.** O285, O267, O41, O65; proposal 0024 §7 and §9; docs/ops/spikes/2026-12-28-a-key-for-the-player.md.
*Note (2026-12-28, the owner to Grace, right after).* "we will still show the answers in the chatbox, so they will be
visible. one thing we need to do though is to signal for the player that there is a choice to be made, so if the player
does not answer within 10-15 seconds, then prompt the NPC to explain there is a choice to be made." So the answers stand
in the chat box as ever, and after 12 seconds of silence before an open question the person says in their own words that
there is something to choose, and what. Settled by us: they say it once a question, and the time stands still while the
player types.

*Note (2027-01-01).* What was to be seen first has been seen (package 77, round 71): with the chat box open and arrows
and letters typed into it, the lit line of the game's list was the same in all 2,263 looks. So every road by which the
list hears a key is one that the filter covers. The mouse does move the lit line, and a list, a shop and the menus each
have a kind that can be read; a question can come in the list's own window. Which keys are up, down and choose isn't told
by any file, so the first step of the package that chooses is a move down and back up, with nothing chosen.

*Note (2027-01-01, the owner after their round with prealpha.23).* Buying and selling from the floating screen are asked
for: "I couldn't find the buy button, and could not access sell menu", and in the round's notes "I had no runes with this
character so I wanted to sell some, so I can buy something, but I couldn't because I am locked out." So they are covered
from now on, by this entry's own road and no other: single keys through GraceUI's filter, in the game's own windows, with
no write, no call and no hook, tried on a character made for tests, with what can go wrong told beforehand. A fourth key
comes with it, the one the game itself shows for talking. First, a button leads into the game's own page, where the player
buys or sells by hand (prealpha.25). Then, once a reading package has shown what the shop has lit and how its box for the
number of pieces reads, "Buy" on our screen does the whole purchase, behind a switch of its own. Proposal 0024 §10.

*Note (2027-01-01, the owner after their round with prealpha.25).* Every key pressed for them was the right one, and the
game's own page opened each time. But "it seems sell menu does not exist yet in floating NPC menu": a button that leads
into the game's own page for selling isn't what they meant. So selling gets a list on our screen, and then a button that
sells, by the road that "Buy" will take, behind the same switch and with the same checks. Proposal 0024 §11.

*Note (2027-01-02, the owner after their round with prealpha.27).* Over somebody's own list our chat box no longer opens
by itself: "when closing down original game NPC menu and go back to choices menu, the eldennet chatbox automatically
opens, can you turn that off please. going back to choices menu does not mean the user wants chatbox open as well." The
hint stays and the talk key opens it; a plain question still brings it up. This amends O286's signal for lists alone.
Proposal 0024 §13, WHY§2254.

## O287

**May the sentence against repeated offers go in, though it missed its bar by one?** · *2026-12-28 · Decided by the owner: yes*

**Question.** Somebody who wants a thing back, or has goods to sell, brought it up again in every reply, whatever was
said to them. Lore held sentences against it in four rounds (V116 to V119). The one that did best tells the speaker, for
the one reply after they have offered or asked something, that this is said and that the reply is the Tarnished's. With
it and a merchant's new notes together he pressed his goods in none of 24 replies, and every line that hung on the offer
was still answered; but with one of the two models it lost one answer more than the bar written beforehand allows. By
the plan that closed the matter, so it went to the owner. **Options:** let it in all the same, or keep it out.

**Decision.** It goes in.

**Owner's words.** To Lore, 2026-12-28: "Let it in"

**What it changes.** One sentence stands right before "Answer as" in a dialogue prompt's last block, for the one reply
after the speaker's own last one offered or asked something: "You have already said what you offer or ask of them. This
reply is theirs: speak of what they just said, and of nothing else." It isn't lent where the newest line asks for the
offer, for a price or for what the speaker wants, nor where another sentence already says what the turn is about (a line
put again, a deed asked for, a line of the game's to be told, a life in danger). The bar stays as it was written. The
first talks with the built thing are read for what the test left open: that nobody holds an offer back when asked.

**Follows from.** docs/lore/reviews/V119-the-flow-last-round.md; WHY§2120, WHY§2149; NPC §7.3.

## O288

**May the sessions go on without asking?** · *2027-01-01 · Decided by the owner: yes*

**Question.** None was put. The sessions had wound down and begun to ask before small steps.

**Decision.** The sessions decide, go ahead and tell the owner afterwards.

**Owner's words.** To each session, 2027-01-01: "carry on and don't stop for messaging other agents", and right after:
"what I meant is to keep communicating with other agents as before, but don't ask for my permission for messaging other
agents. actually don't ask for permission for anything."

**What it changes.** What a design leaves open is settled by the session that owns it, with its reasons written here or
in the log, and told to the owner in plain words; they can turn it back at any time. Entries marked Open are for what
only the owner can know or want. **What it doesn't change,** as the sessions read it: whatever the owner has ruled out
stays ruled out, the privacy and safety sweep comes before everything that leaves, and a bound the owner set isn't moved
by this sentence. A step past such a bound (another place written in the game's memory, a hook, a call of its code,
buying, the game's own window or lines hidden) is left undone, or is built behind a switch of its own that is off, with
what can go wrong said beside it, so that turning it on is theirs.

**Follows from.** The working rules of `CLAUDE.md`; O86, O261, O268, O286.

## O289

**How long may a reply be, and who says so?** · *2027-01-02 · Decided by the owner*

**Question.** None was put: the owner found one character's replies "extremely short", "split into two separate
sentences" that "don't always follow each other", and the task's words "in at most 25 words", a number that each profile
had for itself (10 to 45).

**Decision.** One limit for everybody. The number for a single character stays as a switch of the player's, off for
everybody as shipped.

**Owner's words.** To Lore, 2027-01-02: "remove that, we only need a global one", and: "we can keep the setting itself,
but make it toggle, so when toggled on for an NPC, the user can set unique limit for that NPC. off by default for every
NPC (so all of them use global limit)".

**What it changes.** "Longest reply, in words" stands on the Behaviour page (Conversation), 10 to 80, 60 as shipped
(`replies.words_max`). On a character's page a switch, "A limit of their own", and beside it the number. No shipped
profile sets a number, nor a stage of one; where an older file has one it is passed over. A line said unasked keeps its
20 words, or a player's own limit below that. At most three sentences, as before. Whether the prompt names the number at
all is being measured (V141).

**Follows from.** NPC §3.1 and §8.5; WHY§2255, WHY§2256.
