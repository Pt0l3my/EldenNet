<!--
EldenNet's roadmap, for EldenNet and GraceUI: the one source. Edit it by hand;
tools/roadmap/build.py turns it into the page docs/roadmap/index.html.

  ## S8 Adopting the engine [planned]    a stage: "## ", its id, its title, a status in brackets
  ### S8.1 The blueprint                 a step: "### ", its id (the stage's id, a dot, a number)
  - S8.1.d Fold the changes in [next]    a part: "- ", its id (or just its letter), title, status
    - needs: S6.1.c, b                   ids of anything, any stage; a bare letter is a part here
    - refs: DESIGN§7.8, O46, G4          codes or repository paths, commas or spaces
    - gives: one line on what it gives

Fields (needs, refs, gives, status) under a heading, not indented, belong to the stage or step;
indented (spaces or a tab) under a part, to the part. A line that is none of these, under a
heading, is its note. A part's bare letter is its id only when it is the next letter in its step
and the title after it doesn't start in lower case ("- a new part" has no id, and is reported).
An unknown field, a status written wrong ([Planed], [next ]) and an empty title are reported.
Statuses: done, active, next, planned, waiting (on the owner: only they can do it), idea. A part
with no status is planned (once tools/workplan/tasks.json exists, it takes its tasks' status); a
step or stage with none takes its parts'. Ids are never renumbered: a dropped part keeps its id
and says so, and a new part takes the next free letter.

References: the codes of EldenNet's wp index (DESIGN§16.2, MEM§12, NPC§4.8, SN04, ER07, REVIEW,
CLAUDE), the owner's decisions O1 and on (docs/DECISIONS.md), GraceUI's own
(GraceUI:DESIGN§10, its owner decisions G1 and on, its design log GraceUI:D67, and
GraceUI:<path>), checked against GraceUI's files when its checkout sits beside EldenNet's, or
repository paths, which must exist. Spike names in titles (S0-A to S0-E, S1 to S10, X1 to X3,
DESIGN §16.1) are spikes, never ids. No game text, no character or place names of the game, and
nothing personal: the page is published.

Build: python3 -I tools/roadmap/build.py, in the same commit as any edit to this file or the tool;
check: the same with --check, which also fails when the page is no longer what the source builds;
tests: python3 -I -m unittest discover -s tools/roadmap. Publish: build with --fragment FILE,
sweep FILE (privsweep files FILE), then publish it to the roadmap's page on claude.ai, at the same
address every time, kept private:
https://claude.ai/artifact/1HQVhkTsKhgR1EdkqUijxk (private; first published 2026-11-07;
slug 024a612a-24db-41f3-b91d-c0b13685df61).
-->

# EldenNet's roadmap

- updated: 2026-12-27
- refs: DESIGN§0, DESIGN§16, DESIGN§19, GraceUI:DESIGN§0, GraceUI:DESIGN§10, CLAUDE

EldenNet is an LLM-driven NPC framework for Elden Ring, based on SkyrimNet with its author's
approval; GraceUI is a UI framework for Elden Ring mods, of its own, that every EldenNet release
carries and whose first user is EldenNet's menu and dashboard (G14). This one roadmap covers both.
The design is done and decided, the bio's five layers included (O46). EldenNet builds its own
engine on SkyrimNet's proven logic (O84). Its DLL runs in the game on GraceUI, and since 2026-12-24
the owner plays test packages of it: the named characters hold free conversations, remember, speak
up by themselves, are heard through a speech server of the player's own and call out in fights.
What is left of v0.1 to v0.5 is mostly what only play or testers can show; the roster's personas are
drafted from our own notes and reviewed (S14.1.b). EldenNet's increments v0.1 to v1.0 are each
shippable to testers, with GraceUI's milestones beside them. Version 1 stays dialogue-only and
read-only towards the game.

## S0 Research [done]

- refs: RES

### S0.1 SkyrimNet, studied for its design [done]

- S0.1.a Its architecture, conversation pipeline, prompts and characters [done]
  - refs: SN01, SN02, SN03
- b Memory and knowledge; events, perception and triggers [done]
  - refs: SN04, SN05
- c Speech, UI and dialogue; actions, decisions and the game master; the Skyrim engine [done]
  - refs: SN06, SN07, SN08
- d The summary: what EldenNet borrows, and the ideas-only boundary of the time [done]
  - refs: SN00
  - gives: the boundary is replaced by the owner's SkyrimNet decision (S4.2.d).

### S0.2 Elden Ring [done]

- S0.2.a Engine internals and the modding ecosystem [done]
  - refs: ER01, ER02
- b Dialogue and presentation; the game's design and world [done]
  - refs: ER03, ER04
- c Game state and events; prior art [done]
  - refs: ER05, ER06
- d The feasibility summary [done]
  - refs: ER00
- e The game's text taken out of the notes, and the world-stage and quest leads [done]
  - refs: ER07
  - gives: leads only: every fact is verified in game or by a self-test before EldenNet relies
    on it.

## S1 The v1 design [done]

- needs: S0
- refs: DESIGN§0, DESIGN§18

### S1.1 The design panel [done]

- S1.1.a Three proposals: the lean monolith, the split brain and experience first [done]
  - refs: P1, P2, P3
- b Three judges' scorecards: stability, minimalism and the player's experience [done]
  - refs: J1, J2, J3
  - gives: the lean monolith wins, with the other two's best ideas grafted on.

### S1.2 The master design and its detail documents [done]

- S1.2.a The master design [done]
  - refs: DESIGN§0, DESIGN§1.3, DESIGN§17
- b The code architecture, NPCs and dialogue, memory and knowledge [done]
  - refs: ARCH, NPC, MEM

### S1.3 The review rounds [done]

- S1.3.a The adversarial review: consistency, feasibility, scope, licences and readability [done]
  - refs: REVIEW§2, REVIEW§3
- b Three verification passes on the overlay records, and split table cells mended [done]
  - refs: REVIEW§4.3, O25

### S1.4 The owner's first answers [done]

- S1.4.a No me3, no fromsoftware-rs, our own game-access layer and our own event engine [done]
  - refs: O47, O48, O49, O3, O4
- b Every recommended default accepted, and the review's two rules [done]
  - refs: DESIGN§19, O1, O2, O23, O24, O50, REVIEW§4.3
- S1.4.c hudhook pinned at exactly 0.9.3; game text in another language; a note per pattern [done]
  - refs: O25, O26, O27
  - gives: superseded in part by O25 as changed on 2026-11-16: Dear ImGui 1.93.0 and MinHook 1.3.4 replace hudhook,
    held by GraceUI's host (S8.1.e); O26 and O27 stand.

### S1.5 Working tools and records [done]

- S1.5.a The privacy and safety sweep, git's pre-push gate on every repository [done]
  - refs: CLAUDE, O64
  - gives: since 2026-11-15 the sweep lives only in the owner's private repository, installed from that checkout, and
    EldenNet's history was rewritten without it (O64; S7.5).
- S1.5.b wp, the section index for reading the documents cheaply [done]
  - refs: tools/workplan, WP
- S1.5.c llmworker, a client for running prompts on OpenAI-compatible models [done]
  - refs: tools/llmworker
- d The project's records: the decisions files, this roadmap, the showcase and the handover [done]
  - refs: docs/DECISIONS.md, docs/ROADMAP.md, tools/roadmap, docs/showcase, handover-2026-11-07/HANDOVER.md
  - gives: what the owner decided, where things stand and what comes next, kept in the
    repositories, since sessions and their containers end.

## S2 Quest and world awareness [done]

- needs: S1
- refs: DESIGN§10.6, MEM§12, O51

### S2.1 Important NPCs know their quest and the world's stage [done]

- S2.1.a The design: the world view, what each persona knows, the world stages and each persona's road [done]
  - refs: DESIGN§10.6, MEM§12, ER07
- b The final review of quest and world awareness [done]
  - refs: MEM§12.12
- c News raised unasked on a reaction (O28), and every check run as soon as it makes sense (O29) [done]
  - refs: O28, O29, MEM§12.13, DESIGN§16.3

## S3 Speaking up and pacing [done]

- needs: S2
- refs: DESIGN§8.9, DESIGN§9

### S3.1 NPCs speak on their own, within pacing [done]

- S3.1.a Pacing, never counts: own-initiative lines limited by pacing, allowances and context gates [done]
  - refs: O31, DESIGN§9.4
- b Named NPCs speak up for quest business, greetings and news [done]
  - refs: O32, O30, DESIGN§8.9, DESIGN§9.7
- c Autonomy on a timer, for an NPC within range [done]
  - refs: O37, DESIGN§9.8

### S3.2 What the player sets [done]

- S3.2.a Reactions per event type, with their cooldowns, the range and the pacing values [done]
  - refs: O33
- b A page of every NPC type, with what each type may do [done]
  - refs: O38, DESIGN§7.6

### S3.3 What NPCs know of each other and of themselves [done]

- S3.3.a NPC-to-NPC exchanges, a setting on by default [done]
  - refs: O34, DESIGN§9.7
- b Awareness of their own dialogue and state [done]
  - refs: O35
- c Status effects, their own and each other's [done]
  - refs: O40, DESIGN§9.9
- d Combat dialogue for every combatant, boss fights included, never over a scripted line [done]
  - refs: O42, DESIGN§9.10

### S3.4 Grounding and scope [done]

- S3.4.a Positive grounding: the prompt says what has happened, and forbid lists stay in code [done]
  - refs: O36, O86
  - gives: simplified by O86 on 2026-11-15: grounding is the one spoiler mechanism and the guards beside it are dropped
    (S7.13); `forbid` stays code-only, as the topics of the test questions.
- b Version 1 stays dialogue-only and read-only; acts and gestures are later seams [done]
  - refs: O41, DESIGN§13

## S4 Profiles and the roster decisions [done]

- needs: S3
- refs: DESIGN§7.7, DESIGN§7.8

### S4.1 Character profiles [done]

- S4.1.a One profile system at three depths, bosses included, bound only through verified keys [done]
  - refs: O43, DESIGN§7.7, NPC§4.5
- b Calm lines of cards and character profiles wait for spike S8's sleep signal [done]
  - refs: O44
- c Subjects each profile likes to talk about; a director as a later seam [done]
  - refs: NPC§4.6, DESIGN§13

### S4.2 The full roster [done]

- S4.2.a A bio of our own for every named NPC and named boss, general and stage-independent [done]
  - refs: O43, DESIGN§7.8
- b Free conversation and memories for every profiled NPC, the speaker matched by id [done]
  - refs: O45
- c The bio's structure and the roster's reach put to the owner, with a recommendation [done]
  - refs: O46
  - gives: decided 2026-11-16, as revised in proposal 0004: one bio in five layers (S6.2.a).
- d SkyrimNet's author gives EldenNet the engine blueprint, and EldenNet builds on SkyrimNet [done]
  - refs: O53, O84
  - gives: we may use, copy and adapt SkyrimNet's engine and content, credited as its author wishes, with every licence
    and notice file kept. Since 2026-11-15 (O84): our own engine follows SkyrimNet's logic and structure, not its
    prompts, and Min's DLL is neither used nor shipped (S6.1.c).

## S5 GraceUI's design [done]

- needs: S1
- refs: GraceUI:DESIGN§0

### S5.1 The design, its research and the mock [done]

- S5.1.a GraceUI's design, research notes and HTML mock [done]
  - refs: GraceUI:DESIGN§0, GraceUI:docs/research
- b The profile editor's needs, kept for the next design pass [done]
  - refs: GraceUI:docs/profile-editor-needs.md
- c What EldenNet's design must change for GraceUI, listed [done]
  - refs: GraceUI:docs/eldennet-changes.md

### S5.2 The owner's answers, G1 to G10 [done]

- S5.2.a Dear ImGui with the Grace theme in game, the full web UI in the browser [done]
  - refs: G1, GraceUI:DESIGN§2.6
- b A standalone mod that each EldenNet release carries; the browser app in Preact [done]
  - refs: G2, G3, GraceUI:DESIGN§2.7
- c The browser dashboard always on; other devices on the home network only after pairing [done]
  - refs: G4, G9, GraceUI:DESIGN§7.2
- d Every NPC type, and every named NPC's general profile, listed from the start [done]
  - refs: G5, G8, GraceUI:D67
- e A larger text scale on the Steam Deck; later features as WIP entries [done]
  - refs: G6, G7
- f EldenNet keeps the one overlay, and graceui.dll hooks nothing [done]
  - refs: G10, G15, GraceUI:DESIGN§2.9
  - gives: superseded by G15 on 2026-11-08: GraceUI owns the overlay and EldenNet draws through it; folded into both
    designs on 2026-11-15 (S7.8.c).

## S6 Waiting on the owner

- needs: S4
- refs: DESIGN§7.8

The two prerequisites the owner set for the engine work and the roster (DESIGN §7.8), both settled (O84 on 2026-11-15,
O46 on 2026-11-16), and the research into the game's data that went ahead before them (O54). The capture plans
(S6.3.s) are done; what was open in them is superseded or has its place elsewhere (S6.3.v).

### S6.1 Min's engine blueprint [done]

- S6.1.a The owner supplies Min's engine blueprint [done]
  - refs: O53, DESIGN§7.8
  - gives: supplied 2026-11-15: an LLM layer, speech to text, voice detection, text to speech and a prompt engine,
    as a closed DLL with MIT headers; no context engine or content store yet (WHY§95).
- b Read it, keep its licence and notice files, and recommend what EldenNet adopts [done]
  - needs: a
  - refs: WHY§95, O80, O81, O82, O83
  - gives: supplied 2026-11-15: FatelessAiEngine 0.2.0, a closed Windows DLL with MIT headers, kept outside the repositories (WHY§95); proposal 0003 recommends what EldenNet adopts, where it runs, Min's online service and the keys, as O80 to O83.
- c The owner decides what EldenNet adopts, with its licence and the owner's terms recorded [done]
  - needs: b
  - refs: O84, O80, O81, O82, O83
  - gives: decided 2026-11-15 (O84): our own engine, MIT, in C++, on open libraries, following SkyrimNet's logic and structure, not its prompts, with no telemetry; O80 to O83 withdrawn, and Min's DLL neither used nor shipped.

### S6.2 The bio's structure

- S6.2.a The owner decides O46: the bio's fields, and which NPCs v1.0 covers [done]
  - refs: O46, O85, DESIGN§7.8, WHY§96
  - gives: decided 2026-11-16, as recommended (proposal 0004): five layers (first meeting, revealed by verified stages,
    companion, lived per journey, the Tarnished's own), the base game's roster in v1.0 and the expansion's in v1.1;
    followers after v1.0 (O85).
- b Fold O46's five layers into DESIGN §7.8, NPC §3.1, MEM (the lived layer's update job) and the roster pipeline, with GraceUI's roster entries (D67) [done]
  - needs: a
  - refs: O46, O85, O86, G5
  - gives: folded 2026-11-16: the bio's fields in NPC §3.1 and DESIGN §7.8; the lived layer as MEM §13; GraceUI's roster shows `public.summary`, `public.role` and `subjects`.

### S6.3 An early census

- S6.3.a The owner decides O54: whether the numbers-only roster census may run before the blueprint and O46 [done]
  - refs: O54, DESIGN§7.8
  - gives: decided 2026-11-08: nothing is built before the blueprint; the game's data is
    researched and documented now, as standalone research.
- b Research where the game's data can come from: online databases, modding tools and their licences, a Python tool of our own [done]
  - needs: a
  - refs: O54, O48, ER02, ER08
  - gives: a research note for the owner (ER08): the sources, their licences, and how our tools read Smithbox's exports.
- c The owner chooses the source our tools read: Smithbox (O55) [done]
  - refs: O55, ARCH§12.3
  - gives: adopted under ER08's five conditions: MIT, no AI clause; never bundled; numbers only from the owner's own exports.
- d The owner decides how far our tools go before the blueprint (O56) [done]
  - needs: b, c
  - refs: O56, ER08
  - gives: decided 2026-11-08: DataPiler, a tool of its own in a public repository (its decisions DP1 to DP5).
- e A dry run: the owner exports from Smithbox and runs `tools/gamedata/smithbox_inspect.py`, which prints counts only [done]
  - needs: c
  - refs: O56, ER08, tools/gamedata/README.md
  - gives: superseded by DataPiler on 2026-11-08 (h, m): its jobs have read the owner's own data through Smithbox's
    server link since en-0001, so the dry run was never needed; marked done on 2026-11-16.
- f DataPiler's design, asked of the PandorumLLM session by the owner, with DataPiler's request 0001 [done]
  - needs: d
  - refs: O56, O57, ER08
  - gives: the answer to request 0001, adopted as DataPiler's design on 2026-11-08 (DataPiler's DP5 and DP6).
- g The owner creates the empty public DataPiler repository, so its first commit can be pushed [done]
  - needs: d
  - gives: the DataPiler repository, created 2026-11-08; its first commit is on its `design/v0` branch.
- h Build DataPiler from that design: launcher and terminal window, the page, the server link, guided exports, jobs, logs [done]
  - needs: f, g
  - refs: O56, ER08
  - gives: DataPiler 0.1 on its `feat/v0.1` branch, tested here on invented data (362 tests, an end-to-end run in a browser).
- i The coverage map of live tracing for every feature, with its eleven gaps (DATA) [done]
  - refs: O57, DATA
  - gives: 105 pieces of live data: 29 backed by research, 65 waiting on a named spike, 11 gaps, none needing a new kind of game read.
- j The owner decides whether to prepare the live checks before the blueprint (O58) [done]
  - needs: i
  - refs: O58, DATA
  - gives: (b), decided 2026-11-15: capture plans in our own words and the owner's saves before each named boss fight, nothing built.
- k DataPiler's fix round: share files limited to what a feature needs (its DP8), the guard's text check, the expansion and the names' facts [done]
  - needs: h
  - refs: O56, O59
  - gives: DP8 enforced (lineage and a sixth guard check), the text check fixed, the expansion as the owner's setting, the names' wrapper leads checked by data; 396 tests.
- l Where the shared id leads go (O59) [done]
  - refs: O59, ER08
  - gives: a numbers-only research file under `docs/research/`, each lead unverified, until EldenNet's identity data replaces it.
- m DataPiler's first run on the owner's PC, and its first job's share file brought back here [done]
  - needs: k
  - refs: O56, O59
  - gives: 2026-11-08, DataPiler 0.2.0 with Smithbox 2.2.6 on game 2.7.2.0: the character, dialogue and place rows read
    through the server link, and job en-0001's counts. The names' wrapper leads 18, 328 and 428 held (95.5% of the name
    numbers resolve), all in the one English item container Smithbox shows, `item_dlc02`. None of the named rows has the
    game's `[ERROR]` placeholder as its name (the owner's count on the local file), so the counts stand. Counts only, so
    nothing for O59's file yet.
- n DataPiler 0.2.1: placeholder texts no longer count as names, each layer's names checked on its own, the names rows done once `item_dlc02` arrives, and the 0.2.0 run's smaller fixes [done]
  - needs: m
  - refs: O56, ER08
  - gives: offered to the owner; not urgent, as en-0001's counts stand without it. Released on 2026-11-08 and kept by
    every later version (0.2.40 by 2026-11-16).
- o The roster's first ids: DataPiler's jobs en-0002 to en-0004 separate the named characters from the ordinary enemies, and their ids go to O59's research file [done]
  - needs: m
  - refs: O59, O48, ER08
  - gives: name number 0 is the ordinary enemies' default (6,325 of 7,045 rows); 213 real name numbers on 699 rows, in
    `docs/research/eldenring/leads/roster-rows.json`, unverified. DataPiler 0.2.2's job en-0005 adds each name's layer:
    163 names first held by the base game's text and 50 by DLC 1 (the expansion's characters), none new in DLC 2. The 21
    rows whose name numbers hold no text are left out, by the owner's agreement (2026-11-08): the game has no name to show
    for them, so most likely cut or unused characters; revisited if EldenNet meets one in game or with the map work for
    bosses. Open then: bosses may take their bar names from event scripts, not NpcParam; p found them very likely
    numbered by model (WHY§47, WHY§54), each binding left to the in-game check.
- p The bosses' leads: DataPiler's jobs en-0006 to en-0012 find the bosses' rows and their likely bar names, before EldenNet checks them in game [done]
  - needs: o
  - refs: O43, O59, O48, WHY§36, WHY§46, WHY§47, WHY§48, WHY§49, WHY§54
  - gives: the legacy and smaller dungeons and the open world of the base game and the expansion (en-0007, en-0008,
    en-0010 to en-0012, DataPiler 0.2.10 to 0.2.14), in `docs/research/eldenring/leads/boss-leads.json`, unverified:
    442 characters in boss slots of 179 maps, and the 269 character names no NpcParam row uses. 240 of those names
    are numbered 90, a model, then three digits; 98 of the 128 non-human models in the boss slots have such names,
    each in the layer of its map's era: likely the bosses' bar names (WHY§47, WHY§54). 98 of the 101 models so named
    are placed; three are in no boss slot. The binding of each boss to its bar name waits for EldenNet's check in game.
- q The named characters' placements and forms: DataPiler's jobs en-0013 (every map: map, entity, model and dialogue ids of the 699 named rows) and en-0014 (each named row's team and type) [done]
  - needs: o
  - refs: O43, O59, O48, WHY§55
  - gives: `docs/research/eldenring/leads/named-census.json`: 204 of the 213 names placed (422 of 699 rows, 546
    placements), their maps, entity and talk ids, team and type numbers and boss slots; the talk id's map suffix and
    talk-group rule; no numeric link from the flag blocks to the talk groups, which waits for the in-game check.
- r The named characters' flag blocks, from FromSoftSaveManager (Apache-2.0) [done]
  - needs: o
  - refs: O43, O51, O59, WHY§55
  - gives: `docs/research/eldenring/leads/npc-flags.json`: 55 blocks (status, questline stages, 112 progress steps)
    and 6 endings, numbers only, unverified; bound to the roster's ids later, never by the slug.
- s The capture plans, in our own words: S6's expectation scripts, the S1 and S2 capture routes and the checkpoint list, the roster batch by batch [done]
  - needs: j
  - refs: O58, DATA, MEM§6.3, DESIGN§7.8, DESIGN§16.1, WHY§580
  - gives: what each live check records, where and when, so the captures start the day the first build runs.
    Written on 2026-11-24 (docs/design/spikes/capture-plans.md; WHY§580), for a normal playthrough (O58 as amended):
    25 checkpoints, nine S1 routes (the first three v0.1's golden routes, S10.2.c), S2's routes and the ten boss
    fights, S6's scripts in MEM §6.3's shape, the roster in ten base-game batches, and 19 open points (S6.3.v).
- t The owner keeps a save before each named boss fight and each later form of a roster NPC, on their own PC, never committed and never taken online [done]
  - needs: j
  - refs: O58, DESIGN§7.8
  - gives: dropped on 2026-11-16 by the owner (O58's note): no prepared saves; the in-game checks run during a normal
    playthrough once EldenNet runs in game, and a check that fails waits for its next chance.
- u The gear's names: which text entries hold the weapon and armour names, checked on the owner's data (DataPiler 0.2.40, jobs en-0041 to en-0043) [done]
  - refs: DATA§3.1, DESIGN§4.5, WHY§105
  - gives: 2026-11-16: WeaponName (11) and ProtectorName (12) name 80.0% and 76.4% of the rows by row id, and no row needs the expansion's layers; DESIGN §4.5 lists them, and S2 checks them in game.
- v The capture plans' open points: telling Marks apart in normal play, S6's wide watch without GraceUI, v0.1's recording form for S1 (the list's distance and length, the player set's types, each character's class), the S1 and S2 reports, S2's text match without text [done]
  - needs: s
  - refs: WHY§580
  - gives: the 19 open points listed at the end of docs/design/spikes/capture-plans.md, each settled or put to the
    owner before the capture it blocks; the design's stale "prepared saves" wording carries dated notes since
    2026-11-24.
    Superseded (audit of 2026-12-27): the long capture plans were never run as written. Since 2026-12-20 a round aims at
    the table's open fields (WHY§1436); the roster's rows came from the names' check on the owner's PC (WHY§1647); a
    step's number is borne out by ordinary play, in the log (WHY§1701), and nothing waits for it (O209); a common
    fighter needs no detector (O250). Of the 19 points three live on elsewhere: a place with 32 characters for C3
    (S10.3.a), a new cycle seen in play (S14.1.a), and what a golden recording may carry, answered when it was asked
    (S10.3.a).

## S7 Open items

- needs: S5

Work beside the engine and the increments, and the owner's housekeeping.

### S7.1 GraceUI's changes to EldenNet's design [done]

- refs: GraceUI:docs/eldennet-changes.md
- S7.1.a The main menu on F5 through GraceUI, and the bridge (a UiPort in the core) [done]
  - refs: G1, G15, DESIGN§12, NPC§10.6, WHY§1083
  - gives: the overlay's items (eldennet-changes §4) became GraceUI's host's under G15, and what EldenNet keeps of them
    was folded with S7.8.c on 2026-11-15 (eldennet-changes §11).
    Found by the audit of 2026-12-05: the build is done (the F5 menu through GraceUI, and the bridge as its
    publish-and-poll in S11.2.b, S11.4 and en-overlay's space). Left: the design fold, as F10 still stands in DESIGN
    §12 ("settings (F10, safe moments only)") and in about fourteen sections of DESIGN, ARCH and NPC.
    Folded on 2026-12-06 (WHY§1083): no section of DESIGN, ARCH, MEM or NPC names F10 as a key any more. NPC §10.6 is
    now the map from the old panel's sections to the menu's pages (PAGES §4.5, §4.6), and the toasts, the bug report,
    the probes, the editor, the choice panel and Forget name their pages.
- b The local server's items left for EldenNet (eldennet-changes §3 items 2, 3, 4 and 6) [done]
  - refs: G4, G9, G17, G30, GraceUI:DESIGN§7.2, WHY§1086
  - gives: C4's wording, the privacy scrub, F11's address commands and keys bound to their address. The server is
    GraceUI's since G17, our own small server since G30, and EldenNet's side of it (its space registered after its
    gate, its sensitive commands marked, the launcher's first screen) was folded with S7.8.c on 2026-11-15.
    Audited and folded on 2026-12-06 (WHY§1086): dormancy with live views paused, PV5's scrub and D61 were already in
    PAGES; the cookie and request-line rules are GraceUI's since G17; F11's address with Copy address and Open in
    browser is now in DESIGN §14, for when F11 takes input.
- c Criteria, presentation and the compatibility matrix's rows [done]
  - refs: ARCH§12.4, WHY§1086
  - gives: folded on 2026-12-06 (WHY§1086). The menu's cost, the server's criterion, its fades, type sizes and the
    Deck's scale are GraceUI's since G15, G17 and D84 (EldenNet's text now says whose); the toasts take GraceUI's
    notice tones (NPC §10.1); ARCH §12.4 gains the other overlays, GraceUI missing or half-copied, a Setup axis and
    the menu's keys in the input-leak runs, and no longer claims one hook library in the process.
- d GraceUI as its own mod in EldenNet's release, and the small fixes found on the way [done]
  - refs: G2, WHY§1086, WHY§1088
  - gives: folded on 2026-12-06 (WHY§1086): the GraceUI folder's row in DESIGN §11.4, the release carrying GraceUI's
    release byte for byte and checking it (ARCH §2.5), the bug report's versions (PAGES §4.6.8) and the NPC types
    page's order, each kind's own row first (DESIGN §7.6, NPC §4.7). GraceUI's decisions that change EldenNet are
    recorded in DECISIONS.md's last section, as its header promises, and DESIGN §19 points to it (WHY§1088).
- e The roster list and the Playthrough projection [done]
  - refs: G5, G8, DESIGN§7.8, WHY§1086
  - gives: the roster's first-meeting field came with O46's fold on 2026-11-16 (S6.2.b: `public.summary`, `public.role`
    and `subjects`), and its names at the title screen with DATA §3.1's gap 1; eldennet-changes §9 items 3 and 4 remain.
    Folded on 2026-12-06 (WHY§1086): NpcName at the title while Dormant (DESIGN §4.4, ARCH §6.8, S2's case), the
    index's `boss` key, and for the Playthrough page the last-seen point and `PersonaAway` (Away) and the Tarnished's
    audience with a `seen` bit on stored events (Fell), closing DATA §3.1's gaps 1, 2 and 8 in the design. Built with
    S14.3.a.

### S7.2 The profile editor pass [done]

- refs: GraceUI:docs/profile-editor-needs.md, O43
- S7.2.a GraceUI revisits the decisions the editor's needs name (O43), with the needs brought to O46 and O86 [done]
  - refs: O43, O46, O86, GraceUI:D213, WHY§375, WHY§376
  - gives: the needs date from 2026-11-07, before O46 settled the bio the player's own profiles follow (the Tarnished's
    own included) and O86 retired the lints against fixture states (PL7) they assume; SP1's `subjects` came with
    GraceUI's O46 fold on 2026-11-16. Done on 2026-11-22 as a design pass (GraceUI feat/foundations f9c4d17): D2's
    exception recorded (D213); the needs brought to G20, O46 and O86 (GraceUI's proposal 0010 §2); the components
    GraceUI owes put to the owner as G38. EldenNet's answers to proposal 0010 §6 are WHY§377.
- b The editor's pages, fields, validation, commands and its "draft with AI" flow, in EldenNet's pages (PAGES; GraceUI's design held them until G20) [done]
  - needs: a, c
  - refs: PAGES§4.6, WHY§377, WHY§520, WHY§521, WHY§522, WHY§524, WHY§525
  - gives: built on 2026-11-23 (engine wip/s12-editor, merged at c223b6e), on GraceUI 0.2.25's components (floor
    0.2.22): Characters › Named NPCs as a master list, a Profile tab with the general profile (first-meeting fields
    only) and Your notes over the four fields a layer may set; Check runs the content load's own checks, Save checks the
    revision and writes the player's own layer in the overrides folder (the previous one kept), and the content loads
    again once no conversation is open; Draft with AI sends only the player's notes and current text to the draft slot
    and returns proposals, a saved draft marking the layer assisted. A layer keeps its persona's key until the player's
    own characters come (WHY§521). Ships in v0.2, ahead of PAGES' v0.3. The words players read went to the owner.
    The owner's O112 the same day: the words as written, the page in v0.2, and the notes saved on the PC alone (the
    editor's writing commands to be marked sensitive, S11.4.e).
- c GraceUI's components for the editor and the Characters pages: topic families, master-detail in both views, the editor block, slow commands, the text field in game (GraceUI's G38, proposal 0010; protocol 1.5) [done]
  - refs: G38, GraceUI:D57, GraceUI:D169, WHY§375, WHY§377
  - gives: put to the owner on 2026-11-22 and decided the same day, all three as recommended ("All now, in 0.2.x
    (Recommended)", "Keep in memory (Recommended)", "One paragraph (Recommended)"; GraceUI feat/foundations f747f46):
    built now, in the order text field in game, topic families with master-detail, slow commands, the editor, each
    tried on the demo space. Being built. Part a done on 2026-11-22: GraceUI's own text field in game, GraceUI 0.2.18
    (GraceUI's D214, WHY§378; protocol 1.4 and ABI 1.5 unchanged). Next: topic families and master-detail (part b),
    slow commands (c), and the editor block with EldenNet's five additions (d; GraceUI's proposal 0010 §7). Part b done
    the same day: topic families and master-detail, GraceUI 0.2.19, protocol 1.5 (GraceUI's D215, WHY§383). Next: slow
    commands (c), then the editor block with EldenNet's five additions (d). Part c done the same day: slow commands,
    answered within 90 s, GraceUI 0.2.20, protocol 1.6 (GraceUI's D216, WHY§386). Next: the editor block with
    EldenNet's five additions (d), a profile's member keyed as its row (WHY§387). Part d done the same day: the editor
    block in both views with EldenNet's five additions, GraceUI 0.2.21, protocol 1.7 (GraceUI's D217, WHY§391). All four
    parts of G38 are built on GraceUI's side; S7.2.b's Profile tab can be built on them. A save's answer may name the
    master list's next row, chosen: "<key>" (GraceUI 0.2.22, GraceUI's D218, WHY§393), for a named.<param> row that
    becomes mine.<id> (WHY§387).

### S7.3 Follow-ups from the character-profile design

- refs: DESIGN§7.7, NPC§4.8, WHY§1021
- S7.3.a A check-without-saving message, to match GraceUI's profile check [done]
  - gives: built with the profile editor on 2026-11-23 (`profile.check`, 6c93c64b): checked as a save is, nothing
    written (WHY§1021).
- b Whether merchants count as the player's sightings [done]
  - gives: merged into S15.1.c on 2026-12-05, which builds the sightings list: whether a nomadic merchant the
    Tarnished met is offered there (WHY§1021).
- c Whether the unknown-alias error of lint PL3 reveals that an alias exists [done]
  - gives: settled on 2026-12-05 with nothing to change: the catalogue ships as a plain file the player can read and
    override, and the error names no alias and suggests none (WHY§1021).
- d Hash widths [done]
  - gives: settled by what is built: `card_hash` 8 hex digits of BLAKE3 in pool keys, a shipped record's hash (a
    persona's, a layer's `base_hash`) 16 hex digits of FNV-1a 64; both only detect a change (WHY§1021).
- e A card's bark word cap against a character's word cap [done]
  - gives: settled in NPC §4.5: a character's `words_max` (6 to 12) is its bark cap, as a card's `bark_words_max`,
    read from its `base` card when unset, and the one reply length a player's layer may set on it (WHY§1021).
- f Character keys in the bark pool store [done]
  - gives: settled in NPC §9.5: `character:{id}@{profile_hash}/{gates}/{trigger}/{ctx}`; the player's own
    characters' keys go with S15.1.c (WHY§1021).

### S7.4 The LLM Jobrunner

- S7.4.a The request and the read-only review of version 1.2 go to the session that builds it [done]
  - gives: a local job runner for running prompt sets on the owner's own model servers; nothing in the reviewed bundle
    was run. The owner runs 1.2 against their servers (2026-11-16) and asked this session to build 1.3 (c).
- b Its next version reviewed, read-only, before EldenNet's prompt sets run on it [done]
  - needs: a
  - refs: tools/llmworker
  - gives: superseded on 2026-11-16: from 1.3 this session builds and tests the Jobrunner itself (c), from 1.2's
    reviewed source, so no separate read-only review is needed; 1.3 carries the review's nine fixes.
- c Version 1.3: a chat tab for each server (images and text files attached), Check servers and a test jobpack, servers by address with Find servers, an update installed from a dropped zip, DataPiler's job cards, and the 1.2 review's nine fixes [done]
  - needs: a
  - gives: asked by the owner on 2026-11-16, built in a local copy and delivered as a release zip; the owner's
    addresses and names never enter it. Followed the same day by 1.3.1 (d) and 1.4 (e).
- d Version 1.3.1: model-server slots on this PC that are off (Auto, Always or Never), and cards named by the owner's own names [done]
  - needs: c
  - gives: the owner's report on 1.3 (2026-11-16): slots that were off showed as dead servers, and one server twice.
- e Version 1.4: cloud providers (NanoGPT, OpenRouter, any OpenAI-style endpoint) with write-only keys, a spending guard, and a screenshot pasted into Chat [done]
  - needs: d
  - gives: delivered as a release zip on 2026-11-16; keys are kept with Windows' DPAPI, which only the owner's run
    can check (f).
- f The owner's first run of 1.4: a key kept and used on Windows, and a provider's reported costs [done]
  - needs: e
  - gives: dropped on 2026-11-16 by the owner, who has no use for the cloud providers now: "you can remove that
    jobrunner cloud one, not interested in that now". The feature stays in 1.4, untried on Windows.
- g Versions 1.5 and 1.5.1: a server's kind (Text or Decision) and jobpack tasks routed by kind, a job's Tasks, Retry and Run again [done]
  - needs: e
  - gives: delivered as release zips on 2026-11-29; the owner ran X1, C11 and C14 on it (WHY§763, WHY§777). Its
    jobpacks carry pictures, as every version's since 1.2 have, so V1 needs no new version (O215's note, WHY§1139).
- h Its source kept where a container's end cannot lose it [done]
  - needs: g
  - gives: 1.3 to 1.5.1 lived only in a session's local git and were lost with its container. On 2026-12-07 the owner
    sent back the 1.5.1 release zip; it is kept on the branch `chore/jobrunner` of the owner's private repository,
    never in this public one, and later versions are built from there (WHY§1139). Its browser checks were never in a
    release and are gone. Since 2026-12-20 it lives in this repository instead (j).
- i Version 1.6: jobpacks from a folder, or from a zip, 7z or tar archive, in the drop zone [done]
  - needs: h
  - gives: asked by the owner on 2026-12-07 and delivered as a release zip the same day, built on `chore/jobrunner`
    (WHY§1152): folders walked in the page, archives opened in memory by their first bytes under caps, with a 7z reader
    of our own; 207 unit tests, browser checks again in `tools/e2e` (the drop zone's, not in a release), and 1.5.1
    installs it from its Update pop-up.
- j Its source kept in this repository, under `tools/jobrunner`, from version 1.9 [done]
  - needs: h
  - gives: asked by the owner on 2026-12-20: version 1.9's files in one commit, without the private branch's history,
    which the owner deletes on GitHub (a session may not delete a branch, WHY§1430); the launcher stays a build product
    (no binaries here); swept, its screenshots looked at, and 225 tests passing from the new place (WHY§1429).
- k Version 1.9.2: one job runs at a time, and the others wait in a queue [done]
  - needs: j
  - refs: WHY§1687
  - gives: asked by the owner and sent the same day, 2026-12-23. A job started while another runs starts by itself as
    soon as that one has finished or is stopped, in the order pressed. 233 unit tests, the page driven in a browser,
    and the update rehearsed from 1.9 and 1.9.1.
- l Version 1.10: a log of everything it does with Download logs as one 7z, and one column a server in a job's Tasks [done]
  - needs: k
  - refs: WHY§1867
  - gives: asked by the owner on 2026-12-25 and sent the same day. A job part way keeps its replies over the update.
- m Version 1.13: each server goes through the queue on its own, and waits for no other [done]
  - needs: k
  - refs: WHY§1687
  - gives: asked by the owner and sent the same day, 2027-01-02: a server that has finished its part of a job starts on
    the next one, so two jobs or more can run at once; k's one job at a time is replaced by it. 255 unit tests, 21
    checks in a browser, and the update rehearsed from 1.12.1.

### S7.5 GitHub [waiting]

- S7.5.a The owner reviews the design pull requests, EldenNet's and GraceUI's [done]
  - gives: merged by the owner: EldenNet #1 to #3 and GraceUI #1 and #2, the last on 7 November.
- b The temporary branches left by the history rewrite deleted [done]
  - gives: deleted by the owner on 2026-11-16; both pointed into the clean history, so they exposed nothing.
- c GitHub Support asked to purge the refs of the pull requests that still reach the rewritten history [waiting]
  - gives: checked on 2026-11-16: the closed pull requests #1 to #5 still reach 102 commits of the old history.
    Today's sweep finds nothing in any of their 372 file versions or in any commit's author, committer or message,
    all from noreply addresses. What remains is the old sweep's `personal.txt`: one word kept as a salted SHA-256
    hash, with its salt beside it. It cannot be read back, but it can confirm a right guess, so the purge stays
    worth asking for if that word is easy to guess.

### S7.6 The public name

- S7.6.a The owner picks EldenNet's public name, at any time before the v0.6 public test [done]
  - refs: O1
  - gives: picked on 2026-11-16: the public name is EldenNet ("EldenNet is fine"; O1's note). The credits keep
    saying it is its own project, not SkyrimNet, and that the game's name is its makers' mark.

### S7.7 An interactive showcase of the menu [done]

The owner asked on 2026-11-08 for a showcase of the menu to click through in the browser, beside the static
showcase; the Skyrizz session advised on how its own is built. The owner chose to wait for Min's blueprint,
and decided the same day that it is part of EldenNet, not GraceUI (G13's later change).
Min's engine arrived on 2026-11-15, with no UI, and EldenNet builds its own (O84), so the question was asked again
(c): built from page data (O87). On 2026-12-06 the drawing moved to GraceUI's real browser view, in a showcase build
of GraceUI's (d), so no small renderer is written in EldenNet (O87's note, WHY§1087).

- S7.7.a The owner decides how it is built (G13) [done]
  - refs: G13, GraceUI:DESIGN§2.5
  - gives: decided 2026-11-08: wait for the blueprint; how to build it is asked again once it has arrived.
- b Build it from EldenNet's page data on GraceUI's showcase build, test it in a headless browser and publish it privately, linked from the static showcase [done]
  - needs: a, c, d
  - refs: G13, O87, WHY§1087, WHY§1094, docs/showcase/showcase.md
  - gives: built on 2026-12-06 from `src/en-overlay/pages` and the invented `tests/pages/world` at increment 0.3 on
    GraceUI 402ab97: its check passed (96 page openings at two widths in both themes), swept, published privately for
    the owner. Left: the link from the static showcase, once the owner shares the page (WHY§1094).
    Closed on 2026-12-22 (GraceUI's GR73): GraceUI's session builds the page from EldenNet's page data and keeps the
    owner's private copy current. The link is one line in the static showcase, added if the owner shares the page.
- c How it is built, asked again in EldenNet now that Min's engine has arrived, and the owner's answer (G13) [done]
  - needs: a
  - refs: G13, O84, O87, WHY§95
  - gives: decided 2026-11-16 (O87, as recommended): from page data, with invented sample data and a small renderer,
    tested in a headless browser and published privately.
- d GraceUI's showcase build: its real view writes one self-contained page from a space's page folder and sample data, with a check [done]
  - needs: c
  - refs: O87, WHY§1087, G13, G19, G20, GraceUI:D359
  - gives: `npm run build:showcase -- <space folder> --out <dir> --increment X.Y --check` in GraceUI's web/, merged in
    GraceUI main 402ab97 (D359): static files with a CSP of their own, `licences.txt` and `showcase.txt`; the check
    opens every rail page at two widths in both themes and fails on a console error, a CSP violation, an off-origin
    request, text under 4.5:1 or an accessibility finding. web/README.md says what a showcase build doesn't do.

### S7.8 GraceUI as a UI framework for any mod

The owner widened GraceUI's scope on 2026-11-08 (G14): a UI framework other modders can use, as
Magelight UI and PrismaUI are for Skyrim; EldenNet requires it and always ships with it, and its
menu and dashboard become GraceUI's first user. G15 to G17 were decided on 2026-11-08 and folded
into both designs on 2026-11-15 (c); G18 to G20 were decided on 2026-11-16 and folded the same day (d).

- S7.8.a A proposal: what the framework changes in GraceUI's and EldenNet's designs, with questions for the owner [done]
  - refs: G14, G1, G10, O25, GraceUI:docs/proposals/0001-ui-framework.md, GraceUI:docs/research/ui-frameworks.md
  - gives: proposal 0001 and the research note FW; the Skyrizz session answered on Skyrim's UI hosts.
- b The owner answers the proposal's questions, G15 to G20 [done]
  - needs: a
  - refs: G15, G16, G17, G18, G19, G20
  - gives: G15 to G17 decided 2026-11-08, as recommended (GraceUI owns the overlay; page data and panels; the browser
    view for every mod that opts in); G18 to G20 decided 2026-11-16, as recommended: the framework opens to other
    modders after EldenNet v1.0, as GraceUI 1.1; no SkyrimNet-derived material in GraceUI; EldenNet's pages and their
    spoiler rules live in EldenNet.
- c Fold the answers into both designs [done]
  - needs: b
  - refs: GraceUI:docs/eldennet-changes.md, GraceUI:DESIGN§2.9, GraceUI:DESIGN§4.13
  - gives: G15 to G17 and the map's G21 to G27 folded on 2026-11-15: GraceUI's DESIGN (the host, D69 to D101, the map
    section), its notes and invariants 15 to 18, eldennet-changes §11, and EldenNet's DESIGN, ARCH and NPC documents;
    what G18 to G20 decide is folded when the owner answers them (d).
- d Fold G18 to G20 now that the owner has answered them: EldenNet's pages, SP1 to SP9 and its halves of PV1 to PV8 move to EldenNet (G20) [done]
  - needs: b
  - refs: G18, G19, G20, PAGES§1, GraceUI:DESIGN§4, GraceUI:docs/eldennet-changes.md, WHY§107
  - gives: folded 2026-11-16: GraceUI's §4 content, SP1 to SP9, PV1, PV2, PV4, PV5, PV8, D61, the fixtures and goldens
    are EldenNet's PAGES under their numbers, with pointers left in GraceUI; GraceUI keeps the frame, search, the
    settings row, PV3, PV6, PV7 and the map (WHY§107); 1.1 opens the framework (G18); GraceUI carries nothing
    SkyrimNet-derived (G19).
- e Where GraceUI's own settings live now that EldenNet's pages are EldenNet's (its menu key, scale and browser view, homed on EldenNet's pages today), and PV3's sentence on paired devices brought to D84 [done]
  - needs: d
  - refs: G20, WHY§107, GraceUI:D79, GraceUI:D84, GraceUI:D115, PAGES§4.5
  - gives: settled 2026-11-16 by GraceUI's D115: GraceUI's own settings (the menu key, the size, the menu's options,
    the browser view's server) are homed on GraceUI's own pages at the rail's foot, with links from EldenNet's pages;
    Home's cards and the World page's switch are EldenNet's (`ui.home_cards`, `ui.show_world`); PV3 says GraceUI keeps
    the paired device's hash, in its user folder.

### S7.9 The map (GraceUI proposal 0002)

The owner asked on 2026-11-14 for an interactive map of the playthrough: quest progress, NPC placements and
trails, world changes and lore notes from memories, with tooltips and glow, over the game's own map read from
the player's game, and optionally opened by the map key.

- S7.9.a A proposal with a mock-up on an invented island, and questions for the owner [done]
  - refs: G21, G22, G23, G24, G25, G26, G27, O51, GraceUI:docs/proposals/0002-map.md, WHY§56
  - gives: proposal 0002 (base map, layers, two views, the map key, glow, lore notes) and the owner's mock-up.
- b The owner answers G21 to G26 [done]
  - needs: a
  - refs: G21, G22, G23, G24, G25, G26
  - gives: answered 2026-11-15, after the research's revised recommendations (f): the player's own game map (G21), still glow (G22), lore notes added by the model with a setting on by default (G23), the map in 1.1 (G24), the map key a setting off by default (G25), the game's own reveal in game (G26).
- c The map spike: the run-time read through the devkit, the fit check (D93), checks in game, the map key [planned]
  - needs: b, S7.11.d, S10.1.a
  - refs: G21, G25, G26, G27, O47, O48, O73, O74, WHY§78, WHY§90, WHY§92, WHY§94
  - gives: the research (e to i) found the sources: the tiles and masks, the areas, the world-to-map fit, and the
    terrain with its floor rule. Left: their run-time read, through the devkit's first version (S7.11.d, O74); their
    checks in game, which need EldenNet in the game (O73); and catching the map key, with spike S4.
    Later (2026-12-22, O231): only the map's area is drawn, nothing outside it. The devkit's reader hands over tiles
    already cut to the map, from its library's interface 4 on (Quarry's QY48).
    The map key's input side is GraceUI's proposal 0017 (2026-11-29), a page key, answered in WHY§739: the game's own
    map key by default (G by the wiki, provisional until the game's key assignments are read), no pad chord, the
    Map page opened on its map block. Its in-game check: does the game read a key unmasked mid-hold as a press?
- d Build the map panel, the `map` projection and the Map page, when G24 says [done]
  - needs: c, S7.8.c
  - refs: G24, GraceUI:docs/eldennet-changes.md
  - gives: merged into S17.1.d on 2026-11-15: G24 decided (a), so the build is part of 1.1, after v1.0, on groundwork
    v1.0 builds anyway (the sightings record, the world stages).
- e Research ahead of the spike: the game's five map tables, their fields and sizes (DataPiler 0.2.19, job en-0015), then their coordinates (DataPiler 0.2.20, job en-0016; DP21 decided) [done]
  - needs: a
  - refs: O48, O59, WHY§58
  - gives: whether the resting places, map points, place names, revealed pieces and the dungeons' conversion carry the coordinates the map needs, verified on the owner's PC.
    Fields verified 2026-11-14 (en-0015: 91 of 91, types as defined; 422, 472, 10, 34 and 196 rows); the values come
    with en-0016, as research material that stays out of the repositories.
    Since then the map tiles: the game's own masks unpacked (en-0027), which name the tiles it draws today and give
    one geometry for every sheet; levels 3 and 4 are an older layout (en-0019 to en-0027, DataPiler 0.2.23 to 0.2.32,
    WHY§62 to WHY§77; en-0029 drew every sheet's levels 0 to 2 whole from the masks, their sizes are measured, and
    en-0031 passed every tile the game draws). The world-to-map fit followed (WHY§78): one transform per open-world
    sheet, to about 20 units, and the underground and the dungeons through the game's own conversion rows, to about 40.
    The areas' image followed (WHY§80, en-0032 and en-0033): the exact shapes of the area names and finer areas at
    4 m. Still open here then: the terrain heights (G27), researched since in g to i (WHY§90 to WHY§94), and catching
    the map key (c).
- f The research's findings put into proposal 0002 (its §14): the base composed from the game's own tiles for the map pieces held, the placements and areas found, G26 put again [done]
  - needs: e
  - refs: G21, G24, G26, WHY§78, WHY§80, WHY§82, GraceUI:docs/proposals/0002-map.md
  - gives: revised recommendations for the owner's G21 to G26; terrain heights, the archives' run-time read and the map key stay with c.
- g Research ahead of the spike: the terrain's heights, from the ground models at three levels of detail (job en-0036) [done]
  - needs: e
  - refs: G27, WHY§89, WHY§90, O48
  - gives: yes (WHY§90): the ground models hold the heights, and the tile numbers in their names alone place them; one 1 km square's 16 tiles meet at their edges (median 0.04 m), open ground agrees with the resting places' heights (0.02 m and 1.34 m), and the 1 km level is enough for the relief (rms 0.03 m from the finest). Left for c: the run-time read, a rule for the gaps (18 to 100% ground per tile here), and the rest of the map.
- h Research ahead of the spike: the expansion's and the underground's terrain, and a far view of the land (jobs en-0037 and en-0038) [done]
  - needs: g
  - refs: G27, WHY§90, WHY§91, WHY§92, O48
  - gives: (WHY§92) the expansion's ground is placed by tile numbers as the base game's, level 2 matches level 0 (rms 0.01 m) and its resting places (7 of 9 within 0.03 m), but its land is partly other models (breaks on about 7% of tile edges), which the far view fills coarsely (a median 0.4 m off, up to 296 m at cliffs); the underground is read whole with its placement file, floors told from ceilings by their facing (5 of 6 resting places on a floor within 0.2 m), up to 34 floors deep. Which floor to show, and the expansion's assets, stay with c.
- i Research ahead of the spike: the underground's floor rule, found on one map and checked on five more (jobs en-0039 and en-0040) [done]
  - needs: h
  - refs: G27, WHY§92, WHY§93, WHY§94, O48
  - gives: (WHY§94) the plain topmost floor fails in four of the five new maps; the revised rule, the topmost walkable floor reachable from where each map's characters and resting places stand (a 2 m grid, steps up to 2.9 m), picks the held-out characters' floor for 86% and otherwise a reachable upper level (14%), never a rock top. Where levels stack, the in-game relief shows the upper one.

### S7.10 Plugins (EldenNet proposal 0001)

The owner asked on 2026-11-15 for an easy way to add plugins to EldenNet: dropped into a Plugins folder and
installed when the game starts, or dropped on the dashboard while it runs, with a restart to finish; and whether
EldenNet may hook as well as GraceUI.

- S7.10.a A proposal: content plugins and code plugins, how they are installed, and EldenNet's own hooks, with questions for the owner [done]
  - refs: O65, O66, O67, O68, O69, docs/proposals/0001-plugins.md, WHY§86, WHY§87
  - gives: proposal 0001: EldenNet's own hook library for functions GraceUI does not hook; content plugins checked like
    EldenNet's own content, from 1.1; both install routes, code never through the browser; a published interface for
    code plugins after v1.0.
- b The owner answers O65 to O69 [done]
  - needs: a
  - refs: O65, O66, O67, O68, O69
  - gives: all five decided on 2026-11-15, as recommended ("all five as recommended").
- c Fold the answers into EldenNet's and GraceUI's designs [done]
  - needs: b
  - refs: DESIGN§2.6, DESIGN§11.4, DESIGN§13, DESIGN§18, ARCH§4, ARCH§11.6, GraceUI:DESIGN§13, GraceUI:docs/eldennet-changes.md
  - gives: R12 and GraceUI's invariant 16 as O65 decided; the plugins layer, the launcher's step and flags, the seam and
    the decision-log rows in EldenNet's design; GraceUI's published hook list (D102) and plugins on its Content packs
    page (D103); the upload route put to the owner as G28.
- d GraceUI's upload route for the dashboard's drop zone [done]
  - needs: c
  - refs: G28, O67, GraceUI:DESIGN§7.2
  - gives: G28 decided 2026-11-15, as recommended: one narrow route on the loopback listener for a space's sensitive file
    commands, with a one-use ticket, refused from paired devices, nothing kept (GraceUI §7.2 item 18). Built on
    2026-11-23 (the route: GraceUI 0.2.26, S11.2.am).
- e Validators and safeguards by kind, and where code plugins run: proposal 0001 §13, with O70 decided as the owner designed it [done]
  - needs: c
  - refs: O70, O71, O72, docs/proposals/0001-plugins.md, WHY§88
  - gives: validators before anything installs, the library-clash check against every installed plugin, the plugin
    cluster outside the game with Detached rows, the plugins-stopped pop-up with four choices, folded into both designs
    (GraceUI D104, D105).
- f The owner answers O71 (the launcher as the crash watcher) and O72 (a sandbox for plugin hosts) [done]
  - needs: e
  - refs: O71, O72
  - gives: both decided 2026-11-15, as recommended: the launcher stays in the background as the crash watcher, crash
    dumps staying on the PC; a sandbox for plugin hosts later, as an option, after a spike.

### S7.11 The devkit and the workbench (O73, O74; DataPiler DP35)

The owner decided on 2026-11-15 that one reader of the game's data of our own, the EldenNet devkit, serves EldenNet in
the game and DataPiler on the PC, and ships nothing of the game; that it works with the game closed too, within safe
limits and with a disclosure of safe use and of what we condemn (O75); that in-game data for research comes from
EldenNet itself, built after its engine (S8; our own since O84); and that DataPiler becomes the workbench and the
replay harness. Since 2026-12-22 (O225) the session Quarry builds it, from c on, and keeps DataPiler.

- S7.11.a The owner decides where in-game data comes from (O73), the devkit (O74) and DataPiler's part (DP35) [done]
  - refs: O73, O74, O48, O53
  - gives: EldenNet in the game, built after its engine (S8; our own since O84); the devkit, shipping nothing of the
    game, at first only while the game runs (O74), with it closed too since O75; DataPiler as the workbench and the
    replay harness.
- b The devkit's design, in proposal 0002 §2: its parts and first version, its safe limits and disclosure (O75), the keys taken from the user's own game, the command-line tool and its browser tools (O78), where it lives (O79) [done]
  - needs: a
  - refs: O74, O75, O78, O79, O48
  - gives: decided 2026-11-15: the devkit works with the game closed, within safe limits and with a disclosure (O75); its browser tools include viewers, never exporting (O78); it ships as part of EldenNet, its features behind Developer mode (O79).
- c The devkit's first check: a file read through it matching Smithbox's copy byte for byte, and the archives read with
  the game closed and while it runs, on the owner's PC through DataPiler [done]
  - needs: b
  - refs: O74, O225, WHY§56
  - gives: begun 2026-12-22 by the session Quarry: a short design first (proposal 0013), then the reader on invented
    files, then the owner's run. Its first unknown is whether the archives' keys can be found in the user's own copy
    of the game, so that is asked first, in a short run of its own (owner, 2026-12-22: "Run key check first").
    Later (2026-12-22, WHY§1481): passed whole on the owner's PC, with the game closed: every archive opened, and the
    index's layout holds. Left: one file's look-up and read on invented files, then the match with Smithbox's copy.
    The key check is merged (engine 3fd172a2).
    Later (2026-12-22, engine 00236723): the reader and the match are merged, checked on three toolchains and fuzzed.
    The match's package is with the owner, with the names job of S13.2.e beside it.
    Later (2026-12-22, WHY§1525): done. 130,397 files compared, all the same, with the game closed; 19,201 more while it
    ran.
- d The devkit's first version: archives, map models, placement files and map textures (the map's run-time read,
  S7.9.c), then text [done]
  - needs: c
  - refs: O74, G27
  - gives: a lead to try, from two loaders read for context (2026-12-11, WHY§1165): a player's mod folders can replace
    files the game loads, so a reading of the install's archives may differ from what the game runs; the devkit is to
    say which it read.
    Later (2026-12-12, K155; WHY§1265): once it reads text, a check on the owner's PC of the talk record's line
    numbers against the game's own tables, counts only, the values staying in the report there (K27).
    Later (2026-12-22, Quarry's QY25; engine 10ecc158): built and tested on invented files: map models, placement files,
    the map's textures and its tile mask, then the text tables (`devkit map`, `devkit text`), each parser fuzzed. Its
    run on the owner's PC gave the numbers measured before (WHY§1550). The second package, with the owner since the same
    day (Quarry's QY28), shows whether the expansion's placement files (version 74) read, holds the talk lines against
    the tables, and looks for the open entity numbers in the event scripts. Quarry writes the decoder for the tiles' BC7
    and BC1 pictures (QY29).
    Later (2026-12-22; engine 4dad5338; Quarry's QY39): the second run read the expansion's placement files (WHY§1574), and the decoder is written
    (WHY§1582). Left: the 218 maps in a form the reader doesn't know (WHY§1581), the talk lines against the tables, and the
    pictures of the real tiles.
    Later (2026-12-22; Quarry's QY48, its log y1.35 and y1.36): all 3,710 tiles of the levels the game draws are the
    exported ones in every pixel, and no map file is refused, the 218 older ones among them. Left: the talk lines
    against the tables, and the tiles cut to the map (O231), which the job en-0056 draws on the owner's PC.
    Later (2026-12-22, Quarry's QY53, its log y1.39): done. The tiles are cut to the map, and the numbers of the lines
    heard are in no text table, in memory or in the files: the way to a line's text goes on through the talk sheet, in
    Lodestar's part (S10.1.k).
- e DataPiler reads through the devkit (its DP35, amending its DP28) and keeps a local index of the game's data [done]
  - needs: d
  - refs: O74, O75, O79, WHY§1556
  - gives: designed on 2026-12-22 by Quarry (DataPiler's design 0003) and passed the same day (K389): a library with a C
    interface that hands over what a reader made of a file, in a package for the owner's PC alone, loaded by DataPiler
    in a process of its own. In slices, each with one check on the owner's PC: the text, then where characters stand
    with their row and talk number, then the map's tiles.
    Later (2026-12-22, WHY§1578): the first two slices agree with Smithbox's reading on the owner's PC, 20,278 of 20,278
    texts and 543 of 543 characters. Left: the unread maps (d), then the tiles.
    Later (2026-12-22, QY48): the third slice too: every tile and every map file read on the owner's PC. Left: the
    pictures with nothing round the map (O231, job en-0056).
    Later (audit of 2026-12-27, Quarry's QS77): the index is DataPiler's own job on the PC, and the maps with nothing
    round them are back, at every level (en-0056). Done.
- f DataPiler imports EldenNet's play recordings [planned]
  - needs: S10.1.a
  - refs: O73
  - gives: recordings are numbers-only JSON Lines, so the import needs no read through the devkit (e) (the plan for
    S10.1.a, 2026-11-16). Not blocked any more: EldenNet's own recording has that form. It waits for the game's first
    update, with i, the only part that asks for it (Quarry's proposal, 2026-12-24).
- g DataPiler's replay harness: recordings replayed through EldenNet's engine outside the game, with the owner's model services [planned]
  - needs: f, S8
  - refs: O74, WHY§1556
  - gives: decided on 2027-01-01 (DataPiler's DP69, under DP68): DataPiler makes no call over the network, and live runs
    stay jobpacks for LLM Jobrunner, which the engine's own tool writes and reads back. What is left waits for
    recordings (f).
- h DataPiler runs the derivation's offline round with EldenNet's devkit tool on the game's executable, checks that the result holds only numbers and wildcarded patterns, and packs it to send (DataPiler DP36) [done]
  - needs: S10.1.a
  - refs: O89, O73
  - gives: stale since 2026-11-22 (audit of 2026-12-05): O102 retired the byte patterns from `gal/`, and R0 now runs
    as `lodestar find` from EldenNet's own package (WHY§363), not as a DataPiler job. Whether DP36 still stands is
    DataPiler's to say.
    Superseded (2026-12-22, O225): Quarry, which keeps DataPiler now, agrees that the package does this job. Nothing
    is built here, and DP36's first half goes with it; its second half is i.
- i DataPiler compares the param and text ids and counts that EldenNet read in game with Smithbox's reading of the files, numbers only (DataPiler DP36)
  - needs: h, S10.1.k
  - refs: O89, O48
  - gives: waits for the game's first update (Quarry's proposal, 2026-12-24). On the build we have, the surveys of the
    layout's rounds have confirmed the same ids by code that shares nothing with the reader, so this would be a second
    look. After an update a new layout has to be believed again: does each character met have the row, model and map
    that the placement files give its entity number, and is each text and row where the files have it.

### S7.12 EldenNet off game (proposal 0002)

The owner asked on 2026-11-15 for EldenNet's dashboard in the browser with the game closed: what EldenNet saved, to
look at, and settings changed off game that apply when EldenNet next loads; and for the devkit's tools in the browser.

- S7.12.a A proposal: the dashboard off game, the settings off game, GraceUI's server for hosts outside the game, the devkit's browser tools [done]
  - refs: O76, O77, O78, G29
  - gives: proposal 0002 §2.5, §3 and §4, with O76 to O79 and GraceUI's G29 put to the owner.
- b The owner answers O76 to O79 [done]
  - needs: a
  - refs: O76, O77, O78, O79
  - gives: answered 2026-11-15: the launcher runs EldenNet's engine off game once it is built (O76 (b); our own engine since O84); all settings but a short list change off game (O77 (a)); viewers in the devkit's tools (O78 (b)); the devkit shipped as part of EldenNet, behind Developer mode (O79).
- c The answers folded into EldenNet's and GraceUI's designs: the launcher's dashboard on EldenNet's engine off game, the settings index's off-game mark, Developer mode and the devkit's tools [done]
  - needs: b
  - refs: O76, O77, O78, O79, G4, O232
  - gives: drafted 2026-12-22 as proposal 0014: the same two DLLs in a small program of ours, which lets the address go
    when the game starts; tried under Wine the same day, GraceUI serving EldenNet's pages with no window. Its two
    questions were O232, decided on 2026-12-23; GraceUI's session has agreed to all that it must give.
    Folded on 2026-12-24, as built: ARCH §4.13, PAGES §4.14, MEM §8.8 and DESIGN §3.2; GraceUI's half is its D408. No
    mark in the settings index: every setting of EldenNet's changes with the game closed.
- d The owner answers GraceUI's G29 (its server for hosts outside the game) [done]
  - needs: a
  - refs: G29, O76
  - gives: decided 2026-11-16, as recommended: GraceUI publishes its server (our own since G30) as a library for hosts
    outside the game, EldenNet's launcher first.
- e GraceUI's server for hosts outside the game, folded into both designs as G29 decided [done]
  - needs: d
  - refs: G29, O76, GraceUI:DESIGN§7.2, ARCH§4.13
  - gives: folded 2026-11-16: `grace-serve` is one library for hosts outside the game under every rule of GraceUI's
    §7.2 (its item 26) and invariant 4, loopback only; G4 widened off game; the launcher serves through it (ARCH
    §4.13, DESIGN §3.2), with the rest of O76 left to c.
- f The owner answers O232: how the dashboard opens and closes with the game shut, and what may be edited there [done]
  - needs: c
  - refs: O232
  - gives: decided 2026-12-23, as recommended: a program of its own that opens the browser and ends by itself, and the
    profile editor and the notes on NPC types at work there too.
- g The engine off game: the off-game start in `eldennet.dll`, the core told so, and a test program [done]
  - needs: c
  - refs: O76, ARCH§4.13
  - gives: 0014 §4 and step 1: no game read, no line ever asked for, the model client for the self-test alone.
    Built 2026-12-22 (engine 4db16c33, WHY§1607), with a fake-game case that starts the DLL with no game.
- h The saved characters: their list, and one opened for reading alone [done]
  - needs: g
  - refs: O76, MEM§8.2, MEM§8.3
  - gives: 0014 §6 and step 2: no backup, no trim and no new epoch; looking changes no byte of a file. Built 2026-12-22
    (engine 4db16c33, WHY§1607).
- i The pages off game: what each shows, the character picker, and the settings' words [done]
  - needs: h
  - refs: O76, O77
  - gives: 0014 §7, §8 and step 3. Built 2026-12-22 (engine 4db16c33, WHY§1608): 27 of the 32 pages, written ahead from
    the same source, with the saved characters on Home and in the header's chooser; checked in a browser at a phone's
    width too. A character picked in a served page is part of j's cases.
- j The program and the address: opening, ending by itself, and giving way to the game [done]
  - needs: f, g
  - refs: O232, G29
  - gives: 0014 §3, §5, §9 and steps 4 and 5, with the fake-game cases; needs GraceUI's "serve only".
    Built 2026-12-23 (engine 2f650c6d, on GraceUI 0.2.152's `GraceUI_ServeOnly`; WHY§1631, WHY§1632):
    `eldennet-dashboard.exe` beside the launcher, started by the player, or by the launcher after a session in which a
    tab was open; it ends when the game starts, ten minutes after the last tab closed, or when it is asked. A browser of
    the tests' own picks a second saved character in the served header (WHY§1641).
    Later (2026-12-26, O232's note, WHY§1990): only while the launcher is open or the game runs: the launcher's window
    starts it and it ends with that, half a minute after its last tab, or with the game's start; never after a session.
- k The devkit's tools in the browser, behind Developer mode [done]
  - needs: i
  - refs: O78, O79, docs/proposals/0013-devkit-reader.md
  - gives: 0014 step 6, with Quarry; each tool its own piece.
    Built by Quarry (0013 §13; in feat/engine at 7d301d85): the self-test (Tools › Devkit), one text by its table and
    number (Game texts) and the three maps (Game map). The images' viewer on 2026-12-24 (Game pictures: 0013 §18, the
    reader by Quarry, the page by Engine Support; engine 2d7b0afb): an item's icon by its number. The models'
    viewer is begun on 2026-12-26 with the owner's yes (O78's note; Quarry builds both halves). Left after it: a content
    plugin against the game's ids once there are content plugins.
    Later the same day (engine f98f3dc5): the models' viewer is in (Game models), in the game's own colours, with a list
    by name of the characters that have a model of their own; whoever's number could tell a turn of their story is on no
    list (WHY§1930).
    Done (audit of 2026-12-27): the check of a content plugin comes with content plugins in 1.1 (S17.1.e). A look at a
    real model on the owner's PC may still bring a small mend.

### S7.13 Spoilers by grounding alone (O86)

The owner decided on 2026-11-15 that the playthrough state, telling each NPC what it knows, what it is doing and its own
part in its quest, is the one spoiler mechanism, and that the design's extra guards go.

- S7.13.a The owner decides how strict spoiler prevention is (O86) [done]
  - refs: O86, O36
  - gives: decided 2026-11-15: grounding only; a few test questions per character check the model's own knowledge.
- b Fold O86 into the designs: the guards (locked-term sets, the output lock, reveal terms and tells, PL7's fixture checks, the second reader's reveal list, the fallback ladder) leave DESIGN, ARCH, MEM, NPC and the tests; GraceUI's SP2 is re-cut; every background job is grounded like dialogue [done]
  - needs: a
  - refs: O86, O36, G5
  - gives: folded 2026-11-16: grounding alone (DESIGN §10.4, MEM §7); test questions per character (NPC §12.1, MEM §7.8); GraceUI's SP2 re-cut as "shown, grounded or impersonal".
- c Plan the light check for models that do not pass C9: the check on each reply that O86 leaves to a later decision [done]
  - needs: a
  - refs: O223, O86, WHY§1416, WHY§1417
  - gives: asked for by the owner on 2026-12-20 (O223, "Plan light check"), after the larger model passed C9 and two
    smaller ones did not. The Lore session drafts the data side, a short list per character and stage measured
    against the three runs' replies (leaks it would have caught, fires on the larger model's clean replies); the
    Engine session drafts where it sits in the reply path, its setting and its log. The plan goes to the owner
    before anything is built.
    Later (2026-12-20, WHY§1420 to WHY§1422): the owner went back to the smaller model A, dropped C, and asked for a
    third round of lines on A first (O223's note): the Lore session's sheet R5, five packs from one head. The plan
    (Lore's sheet L1: a few keys a character, firing only on a word form the turn's own prompt does not hold; fitted
    to the runs, it caught all 13 leaks with no fire in the larger model's 1,503 replies) waits behind it.
    Later (2026-12-20): the plan is whole (L1 with the Engine's half as its section 8), and whether to build it now,
    its default left open until L1's fair test, or to run that test first is put to the owner (O224).
    Later (2026-12-20, WHY§1424, WHY§1425): the owner chose to build it (O224, "Build light check"), and the Lore
    session froze 200 keys for 40 characters (L1 §9) with a simpler rule. The build is d.
- d Build the light check as the two halves plan it, with its switch, its default left open until the fair test [active]
  - needs: c
  - refs: O224, O223, O107, WHY§1424, WHY§1425
  - gives: the frozen keys as fingerprints, firing when a reply holds a key and that turn's own prompt holds no form of
    it; a hard check at the sentence step (asked again once in conversation, then turned aside; barks and pool lines
    dropped), the same on what is stored; one switch beside the model's slot; Requests rows that name no word; the
    harness's counts by model and character. Then the fair test (the Lore session's Q6, three questions a character)
    scored with the engine's own matcher, and the default settled by the owner.
    Later (2026-12-20, engine 625e3259, WHY§1431, WHY§1433): parts (a) and (b) built. (a): the keys as fingerprints in
    lexicon/lightcheck.toml (187 keys for 40 characters, 8 groups of a word's forms, any form silencing its group),
    written by the lexicon tool from the Lore session's plain list, which is never shipped. (b): the conversation's
    hard check, after safety and before promise and banned, asked again once with its reminder, then turned aside; the
    silencing text is the turn's prompt less the Tarnished's quoted lines; features.light_check on for now. Next,
    part (c): own lines, pool lines and what is stored; then (d): the Requests row, the harness's counts, the measure.
    Later (2026-12-20, engine 704f6c53, WHY§1435): part (c) built. A persona's own line, its pool lines and what the
    memory and lived jobs store are checked against the keys their own prompt left live: the own line gives its seed
    or ends before the key, a pool line is refused as hard, light, and a stored sentence or entry is left out. The
    memory job's talk lines that quote the Tarnished silence nothing; a key its checks block names is silenced (asked
    of the Lore session). Part (d) next: the Requests row, the harness's counts and the measure.
    Later (2026-12-20, engine 5b554327, WHY§1438): part (d) built. Each catch is noted on its call's row on AI ›
    Requests, counted by what came of it (asked again, turned aside, cut short, left out) with its keys' short ids,
    never a word; the harness's counts by model and character were in place and are now tested; and `lexicon measure`
    repeats the check over any Jobrunner results file with the engine's own matcher. A first local run over the
    owner's two O208 runs caught one reply in 156 checked. Left: the fair test (Q6), then the owner's default.
    Later (2026-12-21, engine 1ed907c7, WHY§1440): the memory job's checks block silences no key either (the Lore
    session's e269), so a stored sentence naming one is left out and counted; that one catch is a fair one.
    Later (audit of 2026-12-27): nobody has read a result of the fair test (Q6), so this stays open for it, and for the
    owner's default after it.
    Later (2026-12-27, WHY§2071, WHY§2074): a new list of keys (139 for the 40 characters) takes the old one's place,
    since the library had grown past many of them, and a lint (KN22) warns when a key has become common knowledge. The
    fair test's 124 questions are held against today's prompts, and its four jobpacks go to the owner with the next
    package. The count is made both ways, honest denials apart from leaks: more than a few plain denials in a hundred
    turned aside is a question for the owner before the check stays on.

## S8 Our own engine, on SkyrimNet's logic (O84)

- needs: S6.1

### S8.1 Our own engine as EldenNet's foundation

- S8.1.a Design and build the engine's core: the model client and its job slots, decision calls, and the template engine on inja with SkyrimNet's template rules; run it outside the game first; credit SkyrimNet's design [done]
  - refs: O84, O53, O60, NPC§7.1, ARCH§11, ARCH§11.8
  - gives: built 2026-11-16 on the engine branch: en-prompt (the template engine on inja, strict as NPC §7.1 says), en-llm (the client of ARCH §11 with its slots, error classes, health, reasoning retry, backup request and hourly budget, and the decision calls of ARCH §11.8) and the command, with render-prompt, chat and decide; 126 unit tests; a run from template to streamed reply against a local mock; it compiles for Windows.
- b Design what was deferred: memories of other NPCs and their recall, the memory job for NPC-to-NPC exchanges, keepsakes from another NPC's line, context assembly [done]
  - needs: a
  - refs: DESIGN§7.8, MEM§4.5
  - gives: settled in part by f on 2026-11-16: each witness writes its own memory, with schema-bound fields (MEM §2.3),
    and recall after v1 sits behind the Recall seam (MEM §4.5). The caps across the roster, relations between NPCs,
    the exchange job's trigger and numbers, the keepsake from another NPC's line and context assembly stay here.
    Settled since by proposals 0009 and 0010 (O199 to O202, 2026-12-05): which knowledge entries a character reads
    (the deriver at load, the pick by keys and rules) and a keepsake's subject keys for later recall (MEM §2.3).
    Later (2026-12-22, engine e6a7ded1; WHY§1509 to WHY§1513): built are the memory job for talks between NPCs, their
    word as a basis of its own, the caps on memories of others, their part in block 8 and how one NPC has come to see
    another. A witness's own job is built too (engine e6a7ded1, WHY§1515): a blow at another, a death, a boss brought
    down, or two lines of the Tarnished's overheard; `wren_and_kale` plays it to the first talk with the witness
    (WHY§1516). Left here: recall across the roster after v1 (MEM §4.5), and the numbers once play measures them.
    Done (audit of 2026-12-27): recall across the roster is for after v1 and stands in MEM §4.5.
- c The TTS and STT seams, and the bio's file format [done]
  - needs: a
  - refs: DESIGN§13, DESIGN§7.8
  - gives: the template engine and its rules, the LLM client with its job slots and the decision calls, first listed
    here, were built in a and g and folded in f on 2026-11-16 (ARCH §11, ARCH §11.8, NPC §7.1). The bio's file format
    is settled and in use: NPC §3.1's persona record, which every shipped persona file follows (WHY§403). Left: the
    TTS and STT seams, for v1.5 (DESIGN §12 and §13). Closed at the audit of 2026-12-22: the seams move to S17.2.a.
- d The changes folded into DESIGN, ARCH, NPC and MEM, and into GraceUI's pages that show them, with a review pass
  - needs: b, c
  - gives: the event engine, the game-access layer, identity by verified keys, the spoiler
    layers, the gates, pacing and read-only play stay as designed.
- e Re-base the design on C++ for EldenNet and GraceUI's in-game parts (O60; our own engine is C++, O84), and choose the C++ overlay in place of hudhook (O25, G15) with the owner's approval [done]
  - needs: a
  - refs: O60, O84, O25, G15, G30, WHY§103, WHY§104
  - gives: done 2026-11-16: DESIGN, ARCH, NPC, MEM, game data and GraceUI's design re-based from Rust crates on C++20 modules, with the behaviour, numbers and ids unchanged; the overlay chosen by the owner (Dear ImGui 1.93.0 and MinHook 1.3.4, O25 and G15 as changed); GraceUI's server decided as our own (G30), with an independent review's rules folded in (GraceUI D111 to D114, its §7.6); the core-to-overlay hand-off a triple buffer, so the present thread never waits (ARCH C6).
- f Fold in what SkyrimNet 1.2.0 shows our design lacks (WHY§98), and the Skyrizz session's measurements (WHY§99): the reasoning retry, our own decision format, the backup request, stance and concealment, plugin rollback, the store's traps, a generated function reference, grounded background jobs, per-witness memories, evaluation with test questions on the model's own knowledge [done]
  - needs: a
  - refs: WHY§97, WHY§98, WHY§99, O84, O46
  - gives: folded 2026-11-16: ARCH §11 (the reasoning retry, the backup request, the quantisation floor, the hourly budget), ARCH §11.8 Decision calls (new), Augur's stance and concealment (ARCH §8), the store's rules, NPC §7.1's template rules, MEM §3 and §4's per-witness memories and recall, DESIGN §13's plugin interface rules, the evaluation in NPC §12.
- g The engine's next increment: the WinHTTP transport for the Windows build, the local probes and `/v1/models`, Ollama's warm-up, and the asynchronous handle (submit, cancel, events) that the core drives [done]
  - needs: a
  - refs: ARCH§11.1, ARCH§11.3, ARCH§11.4, O84
  - gives: built 2026-11-16 on the engine branch: the WinHTTP transport, loaded by its full path from the system directory, with one conformance suite for it and libcurl, run under Wine; the local probes with the probe and models commands; the asynchronous handle (submit, cancel, the input epoch, events with backpressure, exactly one end per request) and Ollama's warm-up; 125 tests on Linux and 127 under Wine; every command run through the Windows build under Wine (WHY§101).
- h Run the engine on Windows itself, against a local server and a cloud provider: what Wine cannot show (WinHTTP with the system's proxy, TLS with real certificates, IPv6 loopback, cancelling on Windows) [done]
  - needs: g
  - refs: ARCH§11.1, WHY§101, WHY§108
  - gives: run 1 on 2026-11-16 (WHY§108): the home network's llama-server, TLS with real certificates and the tests
    pass, except two WinHTTP checks that real Windows answers differently from Wine (the connect deadline, the TLS
    failure's wording), fixed in m; run 2 the same day, with a cloud key: the reply and the backup request work against
    a real provider, and the cloud decision missed its 1.5 s. Still to run: cancelling a reply part-way, and run 3's
    timings of NanoGPT's candidate models, which choose `cloud-nanogpt`'s (O88, n; ARCH §11.4).
    Waiting on the owner's run 3 since 2026-11-16 (audit of 2026-12-05); with models now run locally through
    Jobrunner (O140), whether its NanoGPT timings are still wanted is the owner's to say.
    Overtaken by play (audit of 2026-12-27): the engine runs on Windows itself in every package since play.2, against
    the owner's own servers. The cloud in the game is S11.1.d's.
- i Build on the designed toolchain: clang-cl and lld-link against the xwin SDK and CRT on Linux (pinned), the SEH reader, sanitizers on the Linux test runs and the first fuzz targets, beside the MinGW build that Wine runs [done]
  - needs: e
  - refs: ARCH§12.1, DESIGN§2.1, WHY§102, WHY§103, WHY§111, WHY§112
  - gives: built 2026-11-16 on the engine branch: clang-cl and lld-link against xwin's CRT and SDK, pinned in
    `cmake/xwin.lock`; en-gal's SEH-guarded copy, its ARCH §6.5 sketch corrected (a never-inlined copy, guard pages
    caught); AddressSanitizer, UBSan and ThreadSanitizer builds and three libFuzzer targets on Linux. Every build and
    test passes, under Wine for the Windows builds.
- j Bring the built engine to the re-based rules: `en-prompt` takes a template source, so `en-core` does no I/O (ARCH §2.3); `LlmRequest` and `LlmEvent` as plain data in `en-proto` (ARCH §2.2); `ffi_guard` on the transports' callbacks (R3) and a note on each cast (R9); no static with a destructor that runs at exit; the SSE caps and the net threads' stacks as ARCH gives them [done]
  - needs: e
  - refs: ARCH§2.3, ARCH§2.4, ARCH§3.1, ARCH§10.2, DESIGN§2.6, WHY§103, WHY§106
  - gives: built 2026-11-16 on the engine branch: `en-prompt` takes a template source (a folder for the tools; memory
    for `en-core`, which then opens no file); `en-proto` holds `ffi_guard` and the model client's messages as plain
    data with their JSON forms (a decision call's rules pick is data); `en-llm`'s foreign entries start with
    `ffi_guard`, its casts carry their notes, its net threads run on 2 MB stacks and ARCH §10.2's caps hold; Clang
    refuses a dynamic initialiser or an exit-time destructor in every module the DLL links. GCC, Clang and Wine pass
    every test.
- k The template engine's last caps: output at most 64 KB and a bound on render steps (ARCH §10.2) [done]
  - needs: j
  - refs: ARCH§10.2, NPC§7.1, WHY§1514
  - gives: built 2026-12-22 (engine e6a7ded1): 20,000 steps a render, a value of 256 KB and 32 levels, 64 KB of text,
    each refused with its place in the template; the longest shipped part takes about 150 steps.
- l The handle's give-way test failed twice in about twenty runs of the suite under heavy load, and in none of about 1,000 since: find the race, from what the test now reports when it fails [done]
  - needs: j
  - refs: ARCH§11.3, WHY§106, WHY§1557
  - gives: found and mended 2026-12-22 (engine 4dad5338): a provider found full is full for the whole pick, so a request waits for
    its own model instead of taking the fallback. 2,000 runs with random pauses at the locks held (WHY§1558).
- m Fold WinHTTP's two findings from the first Windows run: the driver's own connect deadline, and a TLS failure told by how far the exchange got [done]
  - needs: h
  - refs: ARCH§11.1, WHY§108, WHY§109
  - gives: built 2026-11-16 on the engine branch (WHY§109): the driver's own connect deadline and TLS failures told by
    phase, the wording a pure function tested on every build; the second Windows package went to the owner the same
    day for run 3, with a step that times NanoGPT's candidate models (O88).
- n A provider for every use, cloud by default (O88): presets with several providers, a slot per use with `actions` and `vision` reserved, OpenRouter's and NanoGPT's presets with measured models, the wizard leading with a cloud key, and Settings › AI with a row per slot [done]
  - needs: m
  - refs: O88, ARCH§11.1, ARCH§11.4, ARCH§11.7, DESIGN§11.5, PAGES§4.5, WHY§108, WHY§110
  - gives: folded and built 2026-11-16 (WHY§110): ARCH §11.1 (a provider for every use), §11.4 (`actions` and `vision`
    reserved, presets in two forms, OpenRouter's `cloud-budget` beside NanoGPT's `cloud-nanogpt`, the 1.5 s rule) and
    §11.7, DESIGN §11.2, §11.3, §11.5 (the wizard leads with a cloud key) and §13, PAGES §4.5 and §4.6.2 (a row per
    slot); the engine reads both preset forms and the reserved slots, with GCC and Clang en_llm 155 cases and Wine
    157. NanoGPT's models wait on run 3's timings (h).

## S9 The roster pipeline

- needs: S6.2
- refs: DESIGN§7.8, O43, O45, O46

128 profiles for the base game by the list of 2026-12-22, 43 of them written before it (O226, WHY§1455, WHY§1555; the
plan had said about 140, and about 170 hours of authoring and capture), on v1.0's critical path (DESIGN §7.8, risk K29).
Drafts come from our own notes, never from game text, and every field is reviewed by hand. Batches go by region or hub,
so that a batch's captures share a stretch of play.

### S9.1 The roster's tools

- S9.1.a The roster scan, draft and verify tools, and the lints PL10 to PL12, built now that O46 is decided [done]
  - needs: S6.2.a
  - refs: NPC§4.8, DESIGN§7.8
  - gives: narrowed by the audit of 2026-12-05: since 2026-12-04 the drafts are written by hand from Lore's notes and
    reviewed on Lore's sheets (S14.1.b, O194), so a draft tool is no longer the route. PL12's provenance check is built
    in the content load. Left: the scan for the census (S9.2.a), the verify tool that matches binding leads to S1's and
    S2's sightings, and PL10 and PL11.
    Closed at the audit of 2026-12-22: Lore's list of 83 took the scan's place (O226), the names check on the owner's
    PC and the pack's check in the running game the verify tool's (WHY§1469, WHY§1526), and PL12's review record holds
    PL11's. PL10, that nobody on the list is without a bio or a reason, moves to S16.1.c, where it decides.

### S9.2 Each batch, up to its review

- S9.2.a The census on the author's machine: names stay local, and the index gets ids and numbers only [done]
  - needs: S9.1.a, S8.1.d
  - gives: its leads earlier, from the game-data research (S6.3, O54).
    Closed at the audit of 2026-12-22: superseded by Lore's list (O226), DataPiler's rows and the names check, which
    gave the index its ids and numbers without a scan (WHY§1478, WHY§1547).
- b A research note per NPC in our own words, with the later truths that give its test questions (O86) [done]
  - gives: under way since 2026-12-04, ahead of the census: Lore's notes for 31 NPCs (docs/authoring/lore/npcs/;
    WHY§980, §985, §986).
    Finished on 2026-12-22, for the 83 of the list too, in Lore's five batches (WHY§1498).
- c A draft from each note, every field reviewed by hand, and a second reader's spoiler review at first-meeting level [done]
  - needs: b
  - gives: bound, evaluated and shipped batch by batch: the first in v0.5 (S14.2), the rest of
    the base game in v0.6 (S15.1.d), all of it verified by v1.0 (S16.1.c).
    Under way since 2026-12-04: thirty-one drafts from Lore's notes, reviewed field by field on Lore's sheets P1 to
    P9, unbound until S6 reads their ids (S14.1.b). Six more on 2026-12-11, the mid-game profiles, waiting for their
    sheet (WHY§1253, WHY§1255). Their sheet, P27, applied on 2026-12-12 (engine 51ae6464; WHY§1258).
    The rest of the base game, as character profiles, is Lore's to write (O226), from its own notes (b), in batches
    by region or hub, once the format (S13.2.e) is on the shared branch; the Engine session is the second reader. The
    plan and the format are in docs/authoring/roster.md. The list is in and accepted (2026-12-22; WHY§1455): 83 to
    write. The first ten follow.
    Finished on 2026-12-22: all 83 are written, reviewed and read a second time (WHY§1498). What is left of each bio,
    its rows and its evaluation, is S14.2's and S16.1.c's.

## S10 v0.1 Eyes

- needs: S8
- refs: DESIGN§16.2

The game-access layer, the event engine and the gates are our own and stay as designed (DESIGN §7.8),
but the code starts on our own engine (O84), so v0.1 follows S8. No LLM yet.
Since G15, GraceUI's 0.1 Host ships with v0.1 (S10.4): EldenNet's banner and its F11 debug view, which
v0.1's testing uses, draw through it. Since O90 the spikes S1, S2, S6 and S7 run without it (S6 and S7 with a
development Mark in the launcher); S0-E's present-hook half, which waited on it, is done (S10.1.g).

### S10.1 The spikes for v0.1, in game

- refs: DESIGN§16.1
- S10.1.a The spike and recording build, its recordings in numbers that DataPiler imports (O73) [done]
  - refs: O73
  - gives: planned on 2026-11-16 in thirteen parts (two builds from one code base). Parts 1 to 10 of the spike
    build are built (2026-11-16 and 17), on the engine's branch, with the package 0.1.0-spike.1 sent for R1 (WHY§197
    to §204); part 10's S0 package and the launcher's smoke run wait for R1's review. Parts 11 (Augur v0.1 with golden
    files) and 12 (en-overlay on GraceUI's ABI 1 preview) started on 2026-11-20, after the layering fix (WHY§211).
    Part 12 built the same day on GraceUI f51bcc7 (engine 9a42539): en-overlay connects to GraceUI on T1 in both load
    orders, with the banner and pause badge as notices, the world-state provider (danger and a game menu as v0.1
    stand-ins), the F11 view on Dear ImGui's core behind `debug.panel`, the Mark on GraceUI's hotkey with the launcher's
    Pause as the fallback, and the launcher's GraceUI pre-flight (E12); tested against a fake GraceUI table and end to
    end under Wine with GraceUI's test build on Direct3D 12 (WHY§215 to §221). Part 11 built the same day (engine
    47fd54a): en-augur v0.1, pure and game-neutral, run in every core step with 25 shipped rule files; the `.scn`
    scenario language, `eldennet-engine golden` and three synthetic routes with golden files; `replay` driving Augur
    from recordings; the property and backpressure tests; about 26 µs a busy step (WHY§222 to §226). Part 12 moved to
    GraceUI 3f1352b the same day: an unbound hotkey answered as such, the helper's stop-if-absent, GraceUI's own
    folder and graceui.toml (WHY§230 to §233). Since 2026-11-22 (O106) R1 is retired, so part 10's R1 package and probe
    mode go (S10.1.f); the S0 package waits on Lodestar's table instead of R1's review (S10.1.b, S10.1.k).
    The numbers-only form that DataPiler imports is the recording as built (ARCH §7.5, schema 1), written by the
    Workshop's "Record this session" (2026-12-24).
    Done (audit of 2026-12-27): the build served the rounds, and its recording is the Workshop's. The captures of S1 and
    S2 were never run as planned (S6.3.v).
- b Spikes S0-A to S0-D: the untouched image, the reader without dearxan (the task before O101), the launcher and offline play, guarded reads [done]
  - needs: a, k, m
  - gives: since 2026-11-22 (O101, Lodestar's L4) S0-A checks the ids of the build's table in place of the finder's hits
    and five patterns, and S0-B the reader on EldenNet's own thread for 2 h in place of the game's task (DESIGN §16.1);
    both wait on L5's first table (S10.1.k).
    Since 2026-11-23 they wait on a ready start's layout (S10.1.m; WHY§460).
    The S0 package built on 2026-11-23 on the table-based start (engine merge of wip/s12-s0; WHY§479 to §487): S0-A
    checks the table's ids at the start and again at its end, the image untouched; S0-B reads 2 h on T2 with its steady
    counts, and says in plain words that it waits while the start's layout is incomplete; S0-C the launcher and offline
    play; S0-D 40 forced faults caught and crashes on request recorded. Each run's facts in its own folder; spike-report
    reads the folder whole; the tester's panel lists each run's steps. Checked on the fake game whole and lacking
    `game_state`, as the real game is today. Open: whether a start stopped at the banner installs the crash filter
    (WHY§484; decided 2026-11-23, WHY§510: it does). Package 0.1.0-s0.1, not yet sent: S0-A, S0-C and S0-D can run on the real game now, S0-B after S10.1.m.
    Package 0.1.0-s0.1 rebuilt from engine 31a98e4 and sent to the owner the same day: the sums, help and version under
    Wine, its nine package cases on the fake game (whole, and lacking `game_state` as today) and the sweep passed.
    Overtaken by play (audit of 2026-12-27): no run of the package is on record. Whether the reader runs in the real
    game without harm is answered by every evening, and the starts that must fail were forced in the stand-in game
    (WHY§1821).
- c Spikes S1 perception and S2 text without GraceUI, and S6's core flags and S7 combat with the launcher's development Mark [done]
  - needs: b
  - refs: O90
  - gives: until O90 (2026-11-16) this part ran on GraceUI's 0.1 Host, with S0-E's present-hook half, now g.
    Planned, not waiting (audit of 2026-12-05): no package holds it for the owner; it waits on b.
    Superseded (audit of 2026-12-27): S1's rows and S2's names came by the names' check and Lodestar's rounds, and are
    read in every evening (S10.1.m, S14.2.b); S6's core flags go the way of every step (WHY§1701); S7 is S13.1.a's. What
    S1 still owes, the signs of an invader and of a called spirit (checks/2.7.2.0-ww.toml), goes with S13.1.a.
- d Spike S8 and S3's additions, on v0.1's recordings [done]
  - needs: c
  - gives: Superseded (audit of 2026-12-27): S13.1.b is the same work, by reading in play.
- e What the review left to measure: the fallback copy's cost, MinHook in the first build (GraceUI's host since G15; with Dear ImGui in place of hudhook since 2026-11-16, O25), the play-time width, a Proton path
  - needs: b, c
  - refs: REVIEW§4.2, REVIEW§4.3
  - gives: MinHook settled (audit of 2026-12-05): GraceUI's alone since G15, and S0-E passed in all five runs with its
    nine hooks (WHY§549). Left: the fallback copy's cost, the play-time width and a Proton path.
- f The derivation round: the game's executable read with the game closed, as a DataPiler job (S7.11.h), then one probe session from the launcher; each returned file reviewed, and its derivation notes written, before anything is relied on [done]
  - needs: a
  - refs: O89, ARCH§6.2, ARCH§6.10
  - gives: R0 ran on the owner's PC (two fixes, then R0c settled the offline facts: WHY§180 to §189,
    docs/ops/probes/), and R1's package was sent. R1 run 1 (2026-11-17, spike.2 after spike.1's launcher failed on
    Windows): the idiom and the task group confirmed, the class names not read (9 of 217), so no call; spike.3 sent
    (WHY§206). Run 2 showed the names are not in the image at all; the owner chose the instances' RTTI (O92), and
    spike.4 was sent (WHY§207). Run 3: CSTask named, every check passed and the call returned ok, but the task never
    ticked at the title screen; run 4 loads a save after the call (WHY§208). Run 4: no tick in the world either, and a
    crash on quit outside our module; spike.5 searches where the task was stored (WHY§209). Run 5 (no other mods):
    the call returned ok, and our task was nowhere in the hub's reachable memory; spike.6 searches all memory and
    summarises the callee (WHY§227). Spike.6 sent on 2026-11-20 (engine fbf4c8b; WHY§234). Run 6: the callee is a
    wrapper handing the group and the task to two inner calls, and 8 of 10.6 GiB held no copy of our task; spike.7
    follows them (WHY§235). Spike.7 sent on 2026-11-20 (engine bddcaa7; WHY§236). Run 7: the wrapper tail-jumps with
    the group and the task to a function that bounds the group by 168 and refuses on a null entry; all readable memory
    held no copy of our task; spike.8 reads that table and the call's return value (WHY§240). Spike.8 sent on
    2026-11-20 (engine 9a6e3ea; WHY§247). Run 8: the call returns 1 and group 110's entry exists, yet nothing keeps our
    task; spike.9 reads the group's own function and its memory (WHY§248). Spike.9 sent on 2026-11-20 (engine
    a51ab03; WHY§258).
    Run 9 (2026-11-21): the call returns 1, and the group's function only null-tests our task and hands it, with one
    word of the entry, to a method of a second singleton (0x2658FB0, not yet read). Nothing in memory keeps our task,
    plainly or tagged, and the group's memory did not change. The launcher's log stopped at the call, so no 30 s text
    was shown and the crash watcher was blocked. Spike.10 reads that method and the second singleton, and the
    launcher's console no longer blocks its watch (WHY§289, WHY§290). Spike.10 sent on 2026-11-21 (engine b5c2966;
    WHY§291, WHY§292).
    Run 10 (2026-11-21): G's method never reads our task; it wraps it in a 32-byte request of its own and hands that
    at once to 0x1267F0 or queues it on G, by one byte of G's. Nothing keeps our task, and the launcher's fix held.
    Spike.11 reads the request's methods, 0x1267F0 whole, G's queue, and the game's own requests and tasks (WHY§293).
    Spike.11 sent on 2026-11-21 (engine da2fdfc; WHY§295).
    Run 11 (2026-11-21): the request runs at once, as its own slot 1, and passes our task on only if group 110's word
    is in a map of the manager's; it was dropped, with no copy left. Spike.12 reads that map at the title and in the
    world, after a save is loaded without a second call (WHY§296).
    Spike.12 sent on 2026-11-21 (engine 5e21387; WHY§299).
    Run 12 (2026-11-21): every group, 110 included, is in the manager's map at the title, and the function it leads
    to removes a task from the group's lists: the derived register_task is the game's unregistration, and its sibling
    is the likely registration. Spike.13 reads the sibling's chain and calls it only if its chain appends (WHY§302).
    Spike.13 not built: on 2026-11-21 a safety classifier stopped the work while game code was being written out, and
    the route is with the owner as O100 (WHY§303). O100 decided the same day: R1's road goes on as Lodestar's work,
    EldenNet's own address library (S10.1.k).
    Since 2026-11-21 (O101, O102) R1's package can make no call: it is legacy until Lodestar's read-only L5 package.
    Superseded by S10.1.k and retired by the owner on 2026-11-22 (O106; WHY§363): R0 lives on as `lodestar find`, and
    R1's package, the DLL's R1 mode and the launcher's `--probe` are removed by Lodestar. What R1 found stays in the log
    and `docs/ops/probes/`.
- g Spike S0-E's present-hook half on GraceUI's 0.1 Host, in both load orders, beside another overlay [done]
  - needs: a, S10.4.a
  - refs: O90, G15, GraceUI:D175, WHY§549
  - gives: planned with the Grace session on 2026-11-20 and run beside R1, independent of our task. GraceUI's side
    built the same day (GraceUI feat/spikes 4dade85, D175): grace-spike.dll, an observer that connects as a mod and
    writes a report of numbers into the folder the launcher names; read-only counters in graceui.dll's test build;
    grace-standin.dll, our own stand-in for another overlay, patching Present before or after GraceUI; and a reader
    with the pass rules. The owner's runs A1 to A4 (both load orders, injected early and late) and A0 (GraceUI alone).
    EldenNet's side: the launcher's spike words s0e, s0e_alone and s4, the spike folder in the game's environment,
    and eldennet.dll making no call into the game in these runs (WHY§241 to §243). EldenNet's side built the same
    day (engine 5c5b3bc; WHY§249 to §251). The owner's package sent on 2026-11-20: engine def31b4 with GraceUI 0.2.2
    at f5c16a2, runs A1 to A4, A0 and B checked on the fake game (WHY§255 to §257).
    Repacked on 2026-11-23 at Grace's request, on the owner's go-ahead: 0.1.0-spikes.2, engine fd6e23f (the release DLL
    with the first conversation) with GraceUI 0.2.22 at b488e3c. BUILD.md's checks passed: the sums, help and version
    under Wine, the six package cases (A2 stalled once under the machine's load and passed three times alone), the 11
    GraceUI cases, GraceUI's spike and spike-after scenarios, its report tool on each run (no row failed), the sweep.
    Sent to the owner the same day (WHY§255's Later line).
    The tester's panel for these runs too, at the owner's request ("implement instruction box overlay for your in game
    tests", 2026-11-23, after Lodestar's advice): each run's steps with their timers, Pause confirming, and a Mark in
    the ring confirming once EldenNet holds it; whether the panel was shown goes into each run's record (WHY§485). To
    be repacked as 0.1.0-spikes.3 with GraceUI 0.2.24. Repacked from engine 31a98e4 with GraceUI 0.2.24 at 9360224 and
    sent to the owner the same day, in place of spikes.2: the sums, help and version under Wine, 14 GraceUI and spike
    cases, the six package cases (the panel ticking through each run's steps), GraceUI's spike and spike-after
    scenarios, its report tool on each run (no row failed) and the sweep passed.
    The owner's run A1 crashed twice the same day, at GraceUI's first Present, before a frame was drawn, beside other
    overlays (WHY§509); with Grace. A start stopped at a banner now installs EldenNet's crash filter (WHY§510).
    A0 (no EldenNet) crashed the same way. The next package adds run A5 (GraceUI and its observer alone) and 200 ms
    state lines, with Grace's test build of the first frames (WHY§511).
    Packed and sent the same day as 0.1.0-spikes.4 (engine 7b8c987, GraceUI 0.2.27 at 2286f20): 15 GraceUI and spike
    cases, the seven package cases, GraceUI's two spike scenarios, its report tool on each run and the sweep passed.
    A5 reached the title and opened GraceUI's menu (WHY§517); the stand-in was the cause of the crashes, so no run loads
    it any more (WHY§518). Open with Grace: the menu's pointer pulled back by the game's cursor (0.2.29), and the
    owner's two decisions on Alt+Tab and Tab. The next package follows them.
    The owner's spikes.4 runs the same day (WHY§529): A5 and B ran to their end (B on the older GraceUI 0.2.24 left in
    the game's folder), A1 fell twice at GraceUI's first Present with EldenNet connected and no stand-in, so its cause
    is open with Grace (WHY§518's Later line). Every run of the next package checks the game's GraceUI against its own
    first (E13, WHY§528), and its chat box takes no mouse (O113).
    Packed and sent the same day as 0.1.0-spikes.5 (engine a64486f, GraceUI 0.2.30 at a04a234: D232's pointer, G40,
    G41 and the observer's fault recorder, 0xC0000374 included): the sums, help and version under Wine, 18 GraceUI and
    spike cases, the six run cases and the other-GraceUI case, and the sweep passed. A1 is kept as it was, so that the
    recorder names the caller if it falls again.
    The owner's spikes.5 runs the same day (WHY§549): S0-E passed in all five runs (A5, A1 to A4), in both load
    orders, beside the Steam overlay and another overlay, and A1 no longer fell; S4 passed all it could measure. Every
    run ended at the quit with the same fault in the game's own teardown, as did a read round without GraceUI
    (WHY§550): with Grace and Lodestar, and a control run with nothing injected asked of the owner.
    Packed and sent the same day as 0.1.0-spikes.6 (engine bf92dbd, GraceUI 0.2.33 at 2e219de: D236's pointer, G42's
    focus ring, the typing test on the keyboard and pad alone, D235's heap guard): 19 GraceUI and spike cases and the
    seven package cases passed. At its title the owner again read EldenNet's banner (O114's "files incomplete")
    as a GraceUI warning: since engine 961cae6 an observer run shows the test run's plain note instead (WHY§565),
    for the next package.
    Packed and sent on 2026-12-06 as 0.1.0-spikes.7, for GraceUI's run B steps 8 and 9 (S11.2.dt).
    Status on 2026-11-27: done. In spikes.5, S0-E passed in all five runs (A5, A1 to A4), in both load orders, beside
    the Steam overlay and another overlay: hooked once with 9 hooks, EldenNet connected, no allocation on the present
    thread after warm-up (WHY§549). The fault at every quit is the game's own (WHY§550, §556). S0-E's input half is
    S11.1.a's.
- h O89 to O91 folded into the designs: the derivation round (ARCH §6.2, §6.10), the spikes without GraceUI and the launcher's Mark (DESIGN §14, §16.1), the third-party rows (DESIGN §16.1) [done]
  - refs: O89, O90, O91, ARCH§6.2, ARCH§4.14, DESIGN§16.1
  - gives: folded on 2026-11-17 with the first in-game build's choices (WHY§159 to §204): ARCH
    §6.2 to §6.5 and §6.10 (the round, what R0c showed, the schemas and the seam as built), §2.3,
    §3.2 with the crash filter, §4.1 and §4.14 (the launcher's options, the watch block, the Mark),
    §5 (not solo means dormant); DESIGN §3.1, §14 and §16.1; dated notes on O89 and O90.

- i Parts 11 and 12 folded into ARCH and DESIGN: the connect and its look (ARCH §1.4, §3.2), T6's calls to GraceUI (§1.2), en-overlay as built (§2.2), the GraceUI pre-flight and E12 (§4.3, §4.7), the Mark's hand-over on Pause (§4.14, DESIGN §14, MEM §6.3), the settings read (§11.5), the DLL's imports (§12.1), and Augur as built (§8) [done]
  - needs: a
  - refs: ARCH§1.4, ARCH§8, DESIGN§14
  - gives: listed by part 12's notes on 2026-11-20; Augur's folds joined when part 11 landed the same day: §8's
    opening (Augur after the lifecycle slice in the same step, WHY§222), §8.4, §8.5 (the rule schema's additions and
    Struck's 1 s window) and §8.7 as settled (WHY§223), §8.12's lossy-run differences (WHY§224) and §7.5's recording
    reader (WHY§225). ARCH §1.4's "As built" bullet (the first build headless) is superseded by part 12.
    Folded on 2026-11-20 (design/v1-proposal, merge of docs/s10-fold-i): ARCH §1.2, §1.4, §2.2, §3.2, §4.1, §4.3,
    §4.7, §4.14, §7.5, §8 (its opening, §8.1, §8.4, §8.5, §8.7, §8.12), §11.5 and §12.1; DESIGN §2.4, §14 and §16.1
    and MEM §6.3 by dated notes; a dated note on O90 (the launcher's Mark kept as the fallback, WHY§217).
- j O96 and O97 folded into the design: the System One api style (ARCH §11.1, §11.4, §11.8, DESIGN §11), and decisions choosing the addressee of the player's lines and of NPC-to-NPC lines (NPC §5, §9.2, §9.4, §9.8, DESIGN §8.1, §9) [done]
  - refs: O96, O97, ARCH§11.8, DESIGN§11.2, WHY§282
  - gives: decided by the owner on 2026-11-21; built with the decisions slot in v0.4 (S13.2.h). Folded the same day
    (merge of docs/s10-fold-j) into ARCH §11.1 to §11.4, §11.8 and §12.2; DESIGN §0, §1.2, §7.8, §8.1, §8.2, §9.7, §11.1,
    §11.2, §16.2, §16.3 and §18; NPC §3.1, §4.5, §5.1, §5.2, §5.7, §6.1, §7.8, §9.2, §9.4, §9.6, §9.8 and §13; PAGES
    §4.6.2, §4.10 and §4.11. Six readings are marked for the owner's review (WHY§282).
- k Lodestar: EldenNet's own address library for Elden Ring, as SKSE's Address Library is for Skyrim, and the services
    built on it, by the Lodestar session (proposal 0005) [done]
  - needs: f
  - refs: O100, O101, O102, O103, O105, O106, O47, O48, O49, O89, WHY§302, WHY§303, WHY§304, WHY§305
  - gives: started on 2026-11-21 by the owner's decision O100, as a part of EldenNet, in a session of its own on a
    larger model (handover-2026-11-21). Stable ids of our own for the game's functions and data, per game build, found
    and checked from the player's own executable with nothing of the game kept but numbers; then what EldenNet builds
    on it, first the game's own way of adding a task (WHY§302). Its first piece is proposal 0005, with its questions to
    the owner. R1's road (S10.1.f) goes on here.
    Proposal 0005 written the same day (docs/proposals/0005-lodestar.md; WHY§304, WHY§305), its questions put to the
    owner as O101 to O103. Its steps: L1 the catalogue, the table's schema 2, its loader and lint, the fake game's table;
    L2 shapes for the accessor, witnesses and digests, `patterns.toml` retired; L3 `lodestar find`, `check` and `diff`,
    report schema 2 (one offline run on 2.7.2.0, game closed); L4 the checks at start and the frame service on EldenNet's
    own thread; L5 a read-only spike package, no call (one run); L6 the members, in read-only rounds; L7 the task
    service's research, later and by the owner's choice. L1 started, since it holds under every answer.
    L1 done on 2026-11-21 (engine fb999ca): `gal/ids.toml`, the catalogue of 20 ids of our own, and layout schema 2 with
    its loader and lint; nothing that runs in the game changes yet (WHY§306). L2's shapes wait on O102; meanwhile the
    resolver's placement and witness checks, on invented images.
    The owner decided O101 to O103 the same day, as recommended: v1 reads from EldenNet's own thread with no call into
    the game, `gal/` holds no bytes from the game (O89 amended), and the library serves EldenNet alone in v1.
    Of L2 and L4, the resolver with its placement and witness checks built on invented images the same day (engine
    c2401d0; WHY§307). L2's first half the same day: the accessor's shape in our own grammar, matched beside the pattern
    with the same accepted sites on invented programs (engine 33cf307; WHY§308). L2 done the same day (engine 6da3291):
    `gal/recipes.toml`'s accessor in use and `gal/patterns.toml` withdrawn, so `gal/` holds no byte of the game (O102;
    WHY§310); digests moved to L7 (WHY§311). R1's package can no longer make its call and is legacy until L5's
    read-only package replaces it. L3's tool and package built the same day (engine ffc172b; WHY§312): `eldennet-engine
    lodestar find` and report schema 2, kind `lodestar`; the owner's offline run (about 5 minutes, game closed) and its
    review come next, then L4.
    The finding package (EldenNet-Find.zip, 0.1.0-lodestar.1) sent to the owner the same day (WHY§313).
    The owner's run on 2026-11-22 (docs/ops/probes/2026-11-22-l3.md): R0c reproduced; the shape at 7,077 places, all also
    the pattern's, the pattern 4 more; the class objects no objects with methods, so O92's way is the only one (WHY§314,
    WHY§315). A second package (0.1.0-lodestar.2) asks why those 4 differ; then the recipe's expected count, then L4.
    The second run the same day: the 4 sites test another register than the one loaded, so they are no manager's slot;
    the shape is right, its expected count is 7,077 on 2.7.2.0, and one class object goes with each static (engine
    4624553; WHY§316). L3 done. Next: L4 (discovery through the table, the reader thread), then L5, the read-only package.
    L4 done on 2026-11-22 (engine 3f65014; WHY§317 to §321): a start takes each id the build's table holds from the table
    and checks it, searching for nothing the table holds; the reader on EldenNet's own thread (T2) with steady reading
    (torn readings dropped, lifecycle changes held for a second sighting, faults confirmed twice); no registration and
    no getter in a v1 start; ARCH §1.2, §3.2, §6.2 to §6.4, §6.10 and DESIGN §2.1, §4.2, §16.1 updated. On the real build
    a start ends at the discovery banner until L5 writes the first table. Next: L5, the read-only in-game package.
    L5 built the same day (engine 7995413; WHY§322 to §325): the read-only round (managers named by their instances'
    classes, the draft table checked as a start checks it, the reader's trial), the launcher's `--read` and the read
    package (0.1.0-lodestar.3); the owner's run (about 15 minutes) is next. After its review: the first table for
    2.7.2.0 enters `gal/` as leads, R1's package and `probe_r1.cpp` retire with the owner's word, and S10.1's items that
    waited on R1's call only for the managers' places are superseded by this round.
    L5 done on 2026-11-22 (engine d8b3777; the owner's run; docs/ops/probes/2026-11-22-l5.md; WHY§326 to §330): eight of
    the eleven managers placed, the reader read-only on the real game for 19 minutes with no fault, and the first table
    for 2.7.2.0 in `gal/` as leads. Open: event_flags, world_clock and messages. Next: a count per lead of the classes the
    image holds under its name (one offline run, game closed), the naming cap lifted, the trial counted by stage; then L6
    (the fields by invariants), which also takes the three if they have no type information. R1's package and
    `probe_r1.cpp` can retire when the owner agrees.
    The count per lead built the same day (engine merge of 9e17bab): in every lodestar report, the classes the image holds
    under each lead's name and its name with Imp, and those deriving from them; a lead with no class of its own named by
    the one deriving from it; naming with no cap; the trial by stage. Its offline run (package 0.1.0-lodestar.4, game
    closed, about 5 minutes) is with the owner; its answer decides how event_flags, world_clock and messages are found.
    The count's run the same day (WHY§331, WHY§332): messages and event_flags have classes of their names, so they can be
    named by their instances; world_clock has none and needs L6's invariants. Next: one more read-only in-game round, with
    instances inside the image read, a read-only search of the data slots for a lead's class, and L6's first invariant
    searches (the play time) on the reader's thread.
    The second read-only round built the same day (engine merge of 2ebeb19; WHY§333 to §335), with the owner (package
    0.1.0-lodestar.5): it looks again for event_flags and messages, and starts L6 with the clock and the play time by what
    their objects hold; its searches ask Windows before they read.
    Its run the same day (WHY§336 to §339): the eight managers and the table the same as in the first session; the reader
    again without fault; no clock in whole minutes and hours; one candidate for the play time; event_flags and messages
    still unnamed. Next: an offline run counting a second accessor shape and alternative names for the three leads, then
    an in-game round with the searches budgeted by time and their hits ranked.
    The second round reviewed with its logs the same day (WHY§340 to §342): messages found behind two slots, lost by a
    fault of the round's and mended; the event flags behind no slot. The third round built (engine 8815db2; WHY§343):
    searches keep what they find, candidates asked for first, a 4 ms share, a member search, five variant recipes of the
    accessor; with the owner (package 0.1.0-lodestar.6).
    The third round reviewed the same day (engine f95f3cb; WHY§344 to §348): nine of the eleven managers named (messages
    by the slot search), twelve leads in the build's table; event_flags and world_clock still open; the variants counted,
    gap_near withdrawn; the play time's candidate the same across two sessions. Next: a fourth round for the last two.
    The fourth round built the same day (engine 0d79ece, Lodestar's 606167d; WHY§351 to §353): the object scan, a wide
    read-only search of the game's private memory that the owner agreed to (O105), naming by a longer name (by_related),
    the flags' store as a lead on trial, the member search over 0x4000 bytes, and the code's references as witnesses;
    report schema 4; package 0.1.0-lodestar.7, its README corrected (engine 539d341), sent to the owner the same day.
    The fourth round reviewed the same day (engine 2522e1f; WHY§354 to §359): the flags' store found behind one of the
    accessor's statics, the world's clock a field of another manager, messages with eight witnesses; 12 leads in the
    table. The scan did not finish and slowed the reader, and stays off (WHY§357). 1008 `event_flags` is the object the
    flags are read through, and 1012 `world_clock` waits for L6 (WHY§359). Next: a round that names the store by O92's
    rule, then L6's first round (the clock's and the play time's fields), no scan. The owner retired R1 the same day
    (O106; WHY§363): Lodestar removes its package, the DLL's R1 mode and the launcher's `--probe`.
    L6's first round built the same day (engine 4c882c3, Lodestar's 24e2918; WHY§365): the watch on the named managers,
    the world's clock and the play time; event_flags named through the store; no scan, after the owner saw the fourth
    round's scan stutter the game for a few seconds (WHY§357). Package 0.1.0-lodestar.8 sent to the owner the same day
    (engine 8e09907; no "Pass time" at a grace in this round, since a jump of hours counts against the clock's test).
    L6's first round reviewed the same day (engine 9050db4; WHY§368 to §371): event_flags named (10 of 11 managers, 13
    leads), the play time's field found in four sessions, the clock not where its class is. R1 removed (O106; WHY§363,
    §372). Next: mend the report's size and the ask-first share, then look for the clock more widely and read along the
    way to a flag.
    L6's second round built the same day (engine eff28bf, Lodestar's 48e5003; WHY§374): the clock looked for in every
    static's object, the flags one step on, save_data by invariant; the report bounded and the ask-first share checked
    after every read. Package 0.1.0-lodestar.9, for the owner's run.
    L6's second round reviewed the same day (engine 0b958f2; WHY§381, §382): save_data placed by invariant (14 leads),
    the reader at 9.6 a second, no slow clock in any static's object (WHY§382's Later line, §385). Next: the clock by a
    jump (the owner lets time pass at a
    grace), the flags' next step reported and watched bit by bit, and the report's fallback graded. Lodestar puts that
    round's plan to the owner first, since it asks more of them than walking about.
    L6's third round built the same day (engine a484129, Lodestar's 9f451ec; WHY§389, §390): the clock by a jump when
    time is let pass, the flags two steps on with a bounded sweep for bits that flip once (about 24 MiB, put to the
    owner first by O105's note), and the report's fallback graded. The owner said yes to the sweep (O105's note), and
    package 0.1.0-lodestar.10 went to them the same day (engine b0a2fa7).
    L6's third round reviewed the same day (WHY§394 to §397): the time of day found (hour and minute in one word behind
    an accessor's static, told by the owner's two passings of time), candidates for the flags' blocks and tree, the
    reader at 9.97 a second. 1012 `world_clock` is that object (WHY§359's Later line). Next: the clock into the table by
    what its object holds; a flag the owner sets checked against the blocks, with the tester's marks (S10.1.l).
    L6's fourth round built the same day (engine 9ba4556, Lodestar's 3030114; WHY§444, §445): the tester's panel and
    its marks for the sweep, the clock written by what its object holds, the play time judged by what it does.
    Package 0.1.0-lodestar.11, for the owner's run.
    L6's fourth round reviewed the same day (WHY§447, §448): world_clock in the table (15 leads), flags seen set at
    the owner's marks. The fifth built (engine be13ea4, Lodestar's 99b3de1; WHY§449): the tree beside the flags read
    once and joined to the marked flips (at most 32,768 records of 64 bytes, about 2 MiB, within the owner's yes of
    O105's note). Package 0.1.0-lodestar.12 sent to the owner the same day (engine 620dcd7).
    L6's fifth round reviewed the same day (WHY§451 to §453): the flags' tree read whole; key, mode and block index
    placed; the flags decode to numbers. Next: the reader's change (a value is an index, WHY§452), a round that reads
    flags by number as the reader will, then the flags' fields into the layout.
    The reader's change made the same day (engine 6d56207; WHY§454): a value is an index. L6's sixth round built
    (package 0.1.0-lodestar.13): the reader's way down the tree tried against the bits the sweep sees, and the divisor
    looked for.
    L6 done as far as its three subjects go (2026-11-23; WHY§455, §456): world_clock, save_data and the event flags'
    fields are in the build's layout as leads (engine 9d8fb57), after ten read-only rounds. Next (WHY§457): a round
    that runs EldenNet's own flags reader on T2 beside the round's tree reader; then the start's use of the layout
    (S10.1.b).
    The eleventh round built the same day (engine 998d078; WHY§458): EldenNet's own reader on the flags, alone, through
    the build's layout, compared with the round's tree reader and the known flag (package 0.1.0-lodestar.14, for the
    owner's run). A ready start still needs one static (`game_state`) and 36 fields (WHY§459): S10.1.m.
    The eleventh round reviewed the same day (WHY§462): discovery through the layout and the backend's flags group work
    on the game (flag 100 read as set, 44 frames, no fault); the marked flags' comparison moves to the twelfth round
    (WHY§464).
    The twelfth round reviewed the same day (WHY§468): the backend's flags group agrees with the game on four flags
    the owner changed and the always-set one (WHY§457's comparison done).
    Done (audit of 2026-12-27): L1 to L6 are done, and the layout's rounds that followed are S10.1.m. L7, the task
    service, stays for later, by the owner's choice when it is confirmed (O101). A new build of the game goes the patch
    drill's way (S15.1.b).
- l A tester's panel for the owner's rounds: each task in order, with a timer and a mark when done (the owner's request) [done]
  - needs: k
  - refs: WHY§398, WHY§396, WHY§444, WHY§445
  - gives: asked by the owner on 2026-11-22, after the seventh read-only round. By Lodestar: in game through GraceUI if
    its overlay can show it there today, else a window of the launcher's own. The tester's marks also tell the round
    when to look. Built the same day with the eighth round (engine 3030114): the launcher's task panel, with --read,
    the tasks in order, timers, Pause or a click to confirm; the confirmations are Marks in the watch block's ring
    (WHY§444, §445). GraceUI's overlay is not cleared for the real game yet (S10.1.g, S11.1.a).
    Proved on the owner's PC in the eighth round (WHY§450); the owner's one change, a button that speaks for its task and
    none for the last, is in the ninth.
- m The layout for a ready start: `game_state`, then the session's, world's and player's fields and the snapshot's mode, by L6's ways [done]
  - needs: k
  - refs: WHY§459, WHY§460, ARCH§6.7, ARCH§6.8
  - gives: counted by Lodestar on 2026-11-23: one static and 36 fields. The order and the rule for leads are Engine's
    ruling (WHY§460): `game_state` first; then pointers and lists by search; then moving numbers by invariant with panel
    tasks (any task with a cost optional); then constants as leads checked by their properties, the session gate's
    failing closed. A start runs with the optional groups off; v0.2's conversation needs its groups too. By Lodestar.
    Begun on 2026-11-23: the twelfth round built (engine 4625fc3, package 0.1.0-lodestar.15; WHY§463): `game_state`
    by a state search over four looks (title, world, title, world), with the owner's agreement to its reading (O105's
    third note). After Engine's read the same day (engine 297f95f; WHY§466): the bits field type, and
    `world_clock.hour`, `world_clock.minute` and `save_data.play_time` in the layout as leads; the round tells each
    look's time and whether the tester overran it (then it names no slot by itself), its waits a minute each.
    Package 0.1.0-lodestar.16, for the owner's run (15 never went out).
    The twelfth round reviewed the same day (WHY§469, §470): `game_state` has one candidate (static 64543992, 1,136
    bytes in; LIKELY, by the owner's word for the slot), not in the table. Next: the thirteenth round confirms it with a
    second character and begins the pointers and lists, after the owner's word on their reading.
    The thirteenth round built the same day (engine merge of Lodestar's 63122b6; WHY§488, §489): `game_state` by two
    saves, and the character search (main_player, the near list, the player set, the player's parts, player_data's
    pointer), with the owner's agreement to its reading (O105's fourth note). Package 0.1.0-lodestar.17, awaiting the
    owner's run.
    The thirteenth round reviewed the same day (WHY§502 to §505): the characters manager's main_player, near list and
    player set, the player's parts holder and the sheet found as leads (LIKELY; not in gal/). The manager's places lie
    past the layout's 0x4000: they are far fields, each read by its own small copy (Engine's ruling, WHY§506), the
    layout's and the backend's sides by Lodestar. game_state: the twelfth round's candidate is ruled out (the owner's
    save file gives the slots; it read 4 for slot 0's character; WHY§507). Next: the fourteenth round looks for the
    field that reads the loaded character's slot in two worlds, then the parts and the moving numbers by invariant.
    The fourteenth round built the same day (engine 6d10b11, merged at 9c33d80; package 0.1.0-lodestar.18): the save's
    slot by the two numbers it must read (the pair search), the character search's look in the world, and the parts
    watch (position by walking, health by a hit and a heal), with the owner's agreement (WHY§531, §532). Awaiting the
    owner's run, after three README changes of Engine's. Next for Lodestar: the far fields (WHY§506), both sides.
    The far fields built the same day (engine 5024ee9, merged at a64486f; WHY§534): the characters manager's places
    are in the layout as leads. The fourteenth round is with the owner (package 0.1.0-lodestar.18).
    The fourteenth round's run was spoilt the same day (WHY§536): GraceUI was loaded in a read round, so the marks were
    the owner's Pause presses, and the game ended with a crash code at the quit. To be run again once the read round no
    longer connects to GraceUI (WHY§537) and the parts watch takes the main player from characters.main_player
    (WHY§538).
    The fourteenth round's rerun built the same day (engine 57f7136, merged at 46f13b9; package 0.1.0-lodestar.19): a
    read round never connects to GraceUI, and the main player by the layout's word. Awaiting the owner's run.
    game_state: leads from the owner's executable the same day (O111; WHY§543): its static 0x3D709A8, the save's slot
    at 0xAC0; the fifteenth round's pair search is to show them in game.
    The fifteenth round reviewed the same day (WHY§551 to §554): the save's slot confirmed in game where the
    executable's study put it (game_state's static, field 0xAC0); health found by the parts watch (part 0 of the holder,
    0x138, maximum 0x13C); position candidates. game_state enters the table in the sixteenth round, by the game's own
    type information. Open: the game's exit code at the quit (0xC0000374 without GraceUI in the process); a control
    run with nothing injected and two short runs asked of the owner to tell the PC from the code.
    The sixteenth round built the same day (engine 920e745, merged at eb1d1c4; package 0.1.0-lodestar.20; WHY§563,
    §564): game_state by the class the leads give, on the pair search's hits; the layout's list judged first; the
    falls and moves ranked. The quit's code is the game's on that PC (WHY§556, §557, §561); it came at every quit
    for an afternoon and evening, then stopped, cause unknown (WHY§562). Awaiting the owner's run.
    The sixteenth round's package (0.1.0-lodestar.20, engine 6ee4d5d, merged at c6472f0) is with the owner after
    Engine's read of its README (sent again with the README corrected, the programs the same). Awaiting the
    owner's run.
    The sixteenth round reviewed on 2026-11-24 (WHY§567 to §569): game_state named by the class the leads give
    and entered in the build's table, with save_slot (engine 8441e8d, merged at b1b2e2b); the near list
    confirmed at the layout's place; health and position as leads in the layout. Next: the seventeenth round
    reads them through EldenNet's own reader (a backend entry beside flags_alone, Lodestar's).
    The seventeenth round built the same day (engine 1a262a7, merged at 5c07157; package 0.1.0-lodestar.21; WHY§571,
    O116): EldenNet's own reader on the world's leads (ErBackend::world_alone): the slot, the main player,
    health, position, the near list, once a second through the layout; the report holds the slot, the health
    and its maximum by the owner's word, never the position. Reviewed by Engine; the package is with the owner.
    Awaiting the owner's run.
    Before a ready start: snapshot() must walk a near list longer than 48 in part, not fault (WHY§572).
    Done the same day (engine 982f09a; WHY§573): the first 48 walked, the whole length kept, only bounds that make
    no sense a fault.
    The seventeenth round reviewed the same day (WHY§574 to §576): EldenNet's own reader read the slot, the main
    player, the health, the position and the near list through the build's layout in the game, with no fault.
    Open: the owner's check of the maximum HP. Next: the rest of the world's and the player's fields, in
    WHY§460's order (the character's other fields, the save data's deaths and the sheet's level and name, then
    field_area, the menus' screen and the session).
    The eighteenth round built the same day (engine b365148, merged at 067b725; package 0.1.0-lodestar.22; WHY§577
    to §579, O117, O118): the character survey under plan 1, for a character's other fields. Reviewed by
    Engine; the package (README at 02b0f27) is with the owner. Awaiting the owner's run.
    The eighteenth round's first run (2026-11-24; WHY§597, §598): the dead bit found (0x1C6, bits 0 and 1), and
    on-screen candidates (first, bit 4 of 0x1C4); the still fields lost to a fault of the survey's at the quit,
    mended (engine bf36cbe, merged at 88aaa16; then de126c7, merged at b511cef: only a pass that is full enough
    replaces the summary). Package 0.1.0-lodestar.23 (de126c7) repeats the round; its README read by Engine.
    The eighteenth round reviewed after its rerun (2026-11-24; WHY§605): a character's handle, kind, model, entity,
    team and the on-screen and dead bits found by the survey and entered as leads (engine e816200, merged at 6771b7e);
    the type and the block open. Next: the nineteenth round reads them through EldenNet's own reader on the near
    list's characters.
    The nineteenth round built the same day (engine 20825c7, merged at 274ab87; WHY§608): EldenNet's own reader reads
    the near characters' handle, kind, model, entity, team and the dead and on-screen bits through the layout, beside
    the survey; twenty checks for the type, the block and the dead bit's rivals. Within O117 (behaviour only), so no
    new question to the owner; README read by Engine. Package 0.1.0-lodestar.24.
    The nineteenth round reviewed (2026-11-24; WHY§610 to §614): EldenNet's own reader and the survey agree on a
    character's seven fields in the game; the type (0x68) and the block (0x38) told by the checks and entered as leads
    (engine cef6833); a layout entry is confirmed once the reader, a second reading and the field's own behaviour agree
    in one run (WHY§614). Next: the save data's deaths and the sheet's level, with the player's block at a crossing and
    the player's own death.
    WHY§614 applied the same day (engine 95a4f73, merged with cef6833 at dcceedf; WHY§615): a field may state its own
    status, and fifteen fields of rounds 17 and 19 are confirmed for 2.7.2.0-ww; every class stays a lead. The merged
    tip passed the fake game's suite under Wine, 140 of 140, GraceUI's cases included. The twentieth round (the save
    data's deaths, the sheet's level, the player's block at a crossing and its own death, with a mark per task on the
    panel at the owner's request) is being prepared, its reading and tasks to be asked of the owner outright.
    The twentieth round built the same day (engine a9d0649 and 5ffdf5a; WHY§623 to §626; O121 to O124): the sheet scan
    for the count of deaths and the level, the main player's block at a crossing and its own death, the clock and the
    play time through the reader; the launcher's panel says what each task gathered. Engine's review asked for a text
    test that holds in every script; any 16-bit unit from U+0020 is now a letter. Package 0.1.0-lodestar.26, README
    read by Engine.
    The twentieth round ran twice and lost its report to the 256 KiB limit after the first mark (WHY§630, §631); the
    read round's report may be 1 MiB now (the owner's word, O126; WHY§632), the round says when it cannot write, and the
    case runs at the game's sizes (engine 033adec, merged at 3d90fe8; package 0.1.0-lodestar.27, README read by
    Engine). Awaiting the owner's third run.
    The twentieth round's third run reviewed on 2026-11-27 (engine fe04479, merged at 2b93764; WHY§654 to §657):
    position, type and block confirmed (28 fields); the sheet's level and name placed as leads from the owner's status
    screen; the dead bit does not mark the main player's death, which is read from the health until a field is
    confirmed; the count of deaths not found. Next: the reader on the sheet, the deaths by behaviour, the player's death,
    the clock in a longer session.
    The twenty-first round built on 2026-11-27 (engine 0ce2889, merged at 27c3b17; package 0.1.0-lodestar.28, README
    read by Engine; WHY§670 to §672): a stand, the tester's death and four minutes in the world, for the clock's and the
    play time's second reading, the count of deaths, the player's death by its health, the sheet through the reader,
    and a character's focus and stamina (O136, O137, O138). The read-state and read-clock cases mended. Awaiting the
    owner's run.
    The twenty-first round ran (2026-11-28; engine a47b845, merged at 73289d5; WHY§707 to §710): the clock's minute
    and the play time confirmed (30 fields), the save data's player data confirmed by the Engine's ruling, the focus
    and the stamina placed as leads (O136), the sheet read through the reader; the count of deaths has a candidate,
    and the hour, the level, the name's length and the player's own death bit wait. The tree's walk starved the watch
    and now yields. Next: the reader on the new leads, then the menus' screen and the loading counter (WHY§460 step 3).
    The twenty-second round is built (engine dca1f5e, merged at d4f7e74; package 0.1.0-lodestar.31, sent to the owner
    on 2026-11-28; O151; WHY§721 to §724, §726): the reader on the focus, the stamina and the count of deaths; the near
    characters' focus and stamina by shape; a scan by phases for the menu's state, the mount, the lock, the count of
    loading screens and the place's id, keeping up to 4,096 fits a pattern; the engine's and GraceUI's ride-alongs. A
    read round starts no store. Awaiting the owner's run, whose presses also decide the talk key (O153).
    Run by the owner on 2026-11-29 (WHY§741 to §745): the hour, the count of deaths, the focus and the stamina
    confirmed (35 fields); the two mosts stay leads until one changes; the scan by phases was starved (one pass a
    phase) and is mended. Next: the twenty-third round, Lodestar's to put to the owner (the four states again, the
    lock's handle, the place by two visits, 0x53B's bit, the level gained).
    The twenty-third round's tasks decided on 2026-11-29 (O157): each state entered twice, the place by grace A to B
    to A to B to A, one level gained and one death; plan 5 (a sixth plan in the watch's table, the block unchanged),
    the lock's handle and the mosts' changes read by span, and a fake-game case at the game's lengths first (WHY§743).
    Round 23 built and verified on 2026-11-29 (package 0.1.0-lodestar.32, plan 5; engine feat/lodestar 8af7021;
    WHY§753 to §755): each state twice, four travels, a level, a fight locked on, one death; the fake game's case at
    the game's lengths passes; its README read by the Engine session. Next: the owner's run.
    Round 23 run and reviewed on 2026-11-29 (WHY§758 to §762): the level and the main player's lock confirmed (37
    fields); leads for the count of loading screens and for a game menu open; the mount and the place narrowed, not
    settled; the lock's unlocked value is all ones, and `read_player` takes it as no lock.
    Round 24 decided on 2026-11-29 (O168): three menus, a mount, a travel, a longer fight, a death and two levels;
    plan 6; the menu's, the load counter's and the ride state's leads read through the reader as counts by span.
    Round 24 built and verified on 2026-11-29 (package 0.1.0-lodestar.33, plan 6; engine feat/lodestar 772bfe1;
    WHY§779 to §781): three menus, two mounts, a travel and back, a fight that spends the focus and the stamina, two
    levels and one death; a watch of listed fields with the menu's values and the changes' times; the menu's state
    watched, not bound; its README read by the Engine session. On the Engine session's review a pass now copies
    nothing past eleven seconds after its mark or past the next mark, counted by phase (engine feat/lodestar 782c750;
    package 0.1.0-lodestar.34, the .33 sent to no one; WHY§780). Next: the owner's run.
    Round 24 run and reviewed on 2026-12-04 (WHY§826 to §833): the count of loading screens and the focus's and the
    stamina's most confirmed (40 fields); the menus' number told as a set of bits by kind of menu, named
    `menus.open_kinds`, a lead to read through the layout; the ride state's lead moved to 0x7C8. Next: round 25 in
    v0.4's order (WHY§833): the menus' bits and the ride state through the layout, the camera's matrix, a spirit
    summon's chr_type and the summoned set, an NPC invader if within reach.
    Round 25 decided on 2026-12-04 (O182): the menus and the Equipment page, two mounts, four camera steps, a spirit
    summoned and an NPC invader, no death and no level; plan 7 (the camera); the camera's matrix found and WHY§812's
    reading tested by counts; the summoned set's place; the near characters' kinds counted.
    Round 25 built and verified on 2026-12-04 (package 0.1.0-lodestar.35, plan 7, the camera; engine feat/lodestar
    5caeff6; WHY§856 to §859): the menus' bits read through the layout as `menus.open_kinds`, the ride state at its new
    place, the camera's matrix sought by what it must be in four steps, and the list search (the first 4 KiB of the
    characters manager and 1 KiB of up to 48 objects, only while a character of an unusual kind is near, counts only;
    O182's Later note); its README read by the Engine session and merged into feat/engine (347a1e3). Next: the owner's
    run.
    Round 25 run and reviewed on 2026-12-04 (WHY§910 to §916; Lodestar's record in docs/ops/probes/2026-11-22-l5.md):
    the menus' open kinds and the ride state confirmed (42 fields); the camera's transform found as leads, WHY§812's
    first reading holding in 46 looks; a spirit's and an invader's type and the summoned set not found (most likely
    not in the near list); no retry button yet (WHY§916). Next: round 26 in WHY§917's order, the camera through the
    layout, the set of players and the summoned set, then the native talk's signals.
    Round 26 decided on 2026-12-04 (O195): the camera's four steps, a spirit summoned and sent away by a rest, a mount,
    a native talk and the NPC invader, no death and no level; the manager's whole object by phases and the player set
    read; a subtitle's place and length sought as counts, never its words (WHY§924). Next: the round's README.
    Round 26 built and verified on 2026-12-04 (package 0.1.0-lodestar.36, plan 8, the sets; engine feat/lodestar
    23e5dd3; WHY§939 to §942): the camera through the layout, the characters manager's whole object with and
    without a spirit, the set of players (eight entries of 112 bytes, less than O195 allowed), the ride state's
    values, two talks with an NPC and an NPC invader; the open kinds' bits named in the layout's new bits table.
    The subtitle's place waits for round 27. README read by the Engine session on 2026-12-05: two edits asked
    (the second talk and the time said as a change from O195; a reflow). Two talks were what the owner agreed (O195's
    note of 2026-12-05, WHY§943), so the README says the one real difference: 12 s a talk, about 17 minutes in the
    game. Sent to the owner on 2026-12-05 (engine feat/lodestar bf99dd3, docs e060e7a; the package rebuilt for its
    README alone; merged into feat/engine at d866d4d). The bits table's tie (`bits = "NAME"`) comes with round 27.
    Next: the owner's run.
    Round 26 run and reviewed on 2026-12-05 (WHY§953 to §962; Lodestar's record in docs/ops/probes/2026-11-22-l5.md):
    the camera through the layout held every statement, and `camera.view` and `view.matrix` are confirmed (WHY§960;
    the field of view stays a lead); a spoken line told by the open kinds' 0x20, now `line`, and 0x80000 renamed
    `held` (WHY§961), with a lead for the talker at the menus' 0x90; the set of players and the near list hold neither
    a spirit nor an invader; leads for the spirit in the characters manager, not told apart from the place. Next:
    round 27 in WHY§962's order, put to the owner by Lodestar.
    The owner's answers the same day (WHY§965): the NPC was the smith, whose own list after his line is 0x80004, so
    `held` covers an NPC's list too; the invader's warning is not 0x20 (WHY§918 does not hold); an invader comes after
    a wait in its area, so each comparison of round 27 is made at one spot. Round 27 agreed by the owner as
    recommended (WHY§966): three places in about 18 minutes, the spoken line's place and length and the set of
    players' neighbours read, three new kinds of number, one talk with subtitles off; plan 9, report schema 28,
    package 0.1.0-lodestar.37. Next: its README, in WHY§962's order.
    Round 27 built and verified on 2026-12-05 (package 0.1.0-lodestar.37, plan 9, the talk; engine feat/lodestar
    6411bca; WHY§987 to §990): three talks with two NPCs (one with the subtitles off) for who is spoken to and the
    spoken line's place and length; a spirit and an NPC invader each against a stand at its own spot; the characters
    manager's words after the set of players. The line's text is known by its shape and never kept; a place's lengths
    are told only where they changed, and text as long as the character's name is passed over. Two things differ
    from the owner's yes (a leave of 10 s and a stand of 10 s after each of the first two talks): told in the README,
    not asked again. README read by the Engine session the same day: three changes asked, one sentence of the
    README and two guards, so that no search begins before the name's length is known and a run cut by a copy's
    end gives no length. Rebuilt the same day (engine feat/lodestar c6fca49, package 0.1.0-lodestar.37 again): the
    search for the line's text begins only once the reader has counted the name's units, and the looks held back
    are counted; a run of text that the copy's end cuts is a sighting and gives no length; the README says of the
    words that nothing but those lengths is written. The two differences from the owner's yes were told at the
    README's top and not asked again (O194). Sent to the owner for the run.
    Round 27 ran on 2026-12-05, twelve marks of twelve, the report clean, nothing cut and no search held back (WHY§1000
    to §1004): the line's bit follows a talk's subtitle, so it is named `subtitle` (WHY§1005); the menus' 0x90 is
    state, not who is spoken to; the spirits found as a lead behind the characters manager's 0x10FA8; the invader,
    who is spoken to and the line's text not yet placed. feat/lodestar c6fca49 merged into feat/engine at 4f5eb01 and
    its layout's notes (ff0dc97, comments only) at 731e3f6. The owner's four answers the same day (Lodestar's record;
    Later lines on WHY§1000 to §1002 and §1005; feat/lodestar 87cc3a0 merged at 563c452): the talk with the subtitles
    off ran in full, so 0x20 is the subtitle's alone; the prayer's subtitle stood with 0x93, so a subtitle on screen
    is either menus' byte at 3; the two spirits are the two characters behind 0x10FA8; the two NPCs sat a few units
    apart, so round 27's 20 fields are leads for who is spoken to. Next: round 28, a sign of speech with the
    subtitles off and who is spoken to from one spot first, then the spirits through the layout, the line's place,
    the invader last. The owner agreed round 28 the same day, as recommended (Lodestar's record, its message 134):
    five talks from one spot (smith, the second NPC, smith; then both with the subtitles off), the spirits stood
    without, with and after a summon, no invader; reading A (the main objects' first 4 KiB twice a second, only
    where and how often something changed at a line's or a talk's start and end), reading B (the text search also
    in the talks without subtitles, and a read of up to 2 KiB where a copy's end cut a run, lengths only) and
    reading C (the spirits' list and its two counts through EldenNet's reader, their kind numbers and looks within
    30 m, no position). Built as plan 10 and report schema 29, package 0.1.0-lodestar.38; the README comes first.
    README read by the Engine session on 2026-12-05 (WHY§1034): its four departures from the owner's words are each
    told and within the yes; the package may go (Lodestar sends it). Lodestar's drafts are WHY§1032 and §1033;
    feat/lodestar 4348854 merges into feat/engine after the current check.
    Round 28 run and reviewed on 2026-12-06 (package 0.1.0-lodestar.38, one run of 404 s, fifteen marks of fifteen;
    WHY§1095 to §1099): the subtitle's state read through the layout and confirmed; the spirits read through the
    layout (251 looks of 252) and kept as leads until a second path in the same run; with the subtitles off a talk
    shows only as the NPC's list after its lines; a sign of talk, who is spoken to and the line's text not settled.
    Next: round 29, an offline look for the game's objects of talk and voice first (O111), then the spirits' second
    path, who is spoken to, a sign of talk from the game's own signals and the text block, each put to the owner.
    The offline look done the same day (WHY§1102): objects of talk, sound and lips found among the statics, leads
    only; round 29's shape agreed with three changes and a guard on the reader's cost (WHY§1103). Next: the owner's
    words on each new reading, then the build.
    The owner's words the same day (O211): every reading about five times as hard, stutter accepted, and the values
    in the report, kept on the owner's PC and Lodestar's scratch folder only; the guard on the reader's cost is
    superseded (WHY§1105). A tape captures in game and every comparison is made offline, with no text, name or
    account id kept (WHY§1106). Next: the build.
    L5, round 29 (plan 11, the tape): built and verified at feat/lodestar 3530a986, package 0.1.0-lodestar.39,
    merged into feat/engine. Its README read by the Engine session: nine points pass, two additions first (WHY§1112
    to §1116). Then the owner's run; after it, the tape's check and offline work: the talk's fields, who is spoken
    to, the line's place, the spirits' second reading (K27).
    Later (2026-12-06, Lodestar's 147 and 148): both additions made at feat/lodestar 2b0a12a8 (merged into feat/engine
    a80a83b, its record into design/v1-proposal cc97849), and package 0.1.0-lodestar.39 built there went to the owner
    the same day. Left: the owner's run and upload.
    Round 29 (the tape, package 39) run and reviewed on 2026-12-07 (Lodestar's 152; WHY§1140 to §1146): fifteen marks of
    fifteen, the tape read (81 MiB, 2,014 looks) and its checker mended (stale fields over noise counted as mixtures,
    feat/lodestar 28464616). The text rule was found too wide: the summon list and the field of view were lost to it,
    so the spirits' second reading and the field of view on foot are still owed. Every talk's end and the subtitles'
    start were timed in the menus' object; no sign yet of speech without subtitles, leads named. The rule is narrowed
    (WHY§1146). Next: round 30, a narrow tape under it; then round 31, the body left by a quest.
    Round 30 (the narrow tape, package 40, feat/lodestar 920c981b) run and reviewed on 2026-12-11 (Lodestar's 157;
    WHY§1156 to §1163): fifteen marks of fifteen, the tape checked (3.9 MiB, 2,338 looks). The field of view by the
    picture's edge is done (K74 closed); who can be spoken to is found as a lead (two NPCs, one build); a talk runs is
    told by a rule of three fields, subtitles on or off, as a lead; a line spoken now has one lead (the streamed sound's
    store); the spirits' handles by a second way stay open. A question to Windows costs about a millisecond in the game,
    so the tape made 3 to 9 looks a second, not thirty; the engine's reader asks none. Next: round 31 under K86 (the
    tape reusing a region's answer, the character at hand seated, the body a quest leaves), the tape's thread made
    allocation-free for the exit code first.
    Later (2026-12-11, K88; WHY§1162, §1163): the probe's own allocations go to a heap of the DLL's, never the game's,
    so in place of an allocation-free tape the round counts the tape thread's allocations and its two threads stop
    once the game's window has gone, then sleep; the owner saw no error box at either exit.
    Round 31 run and reviewed on 2026-12-11 (Lodestar's 162 and 164; WHY§1199 to §1201, §1203 to §1207): the game's own
    talk record found as a lead (the speaker's handle, the number of the line being spoken and the last speaker, the
    same with subtitles off); in the speaker's own data, whom it speaks to and each line's edges; a table of the
    characters around the player by handle, a summoned spirit in it while it exists. The prompt's two fields are
    confirmed in a second round. The tape reads twenty times a second. The game still ends with a silent error after
    quitting (WHY§1200). Next (K117): the game alone and GraceUI alone as baselines, the engine's audit of its
    exit-time destructors, then round 32 with the tape off, the new leads watched by named fields.
    Later (2026-12-11, K119, K123; WHY§1210, §1211): the audit finds no static of ours that can run at exit, by the
    build's rule; and the game alone, started by our launcher offline, ends with the same fault after its window, so
    the error at quitting is the game's own (kept quietly, O115). Round 32 is the next tape, with part 10 and the talk
    record's fields in the watch (one pointer followed), and a separate run at a body a quest leaves, on a new
    character. The owner then ruled the error at quitting no line of work, named in reports as the game's own end
    (WHY§1213). The heap check found a read of freed memory in the bug report's state part, fixed (engine 5418be0c;
    WHY§1212).
    Round 32 built and verified on 2026-12-11 (package 0.1.0-lodestar.42; plan 14, the lines, by read.cmd, and plan
    15, the body, by body.cmd; report schema 33, tape schema 2; feat/lodestar d51dd8bb; K115, K117, K119, K123, K130;
    WHY§1249 to §1252). The thirty-first round's tape again, with the game's talk record read by name at every look,
    and the same fields watched ten times a second with values and times through one pointer (FieldWatch's via). The
    report's world block says who stands within three metres at each mark, the character at hand always among them.
    The tape's writer no longer spares a word that points into a page a moved object held before (the thirty-first
    round's refusal; a unit test holds it). The body's run is a run of its own: two stands of fifteen seconds, by a
    body a quest leaves and by a living NPC, on another character of the owner's. With the owner; the review follows
    the two uploads.
    Reviewed on 2026-12-11 and 2026-12-12 (Lodestar's 172 to 174; WHY§1262 to WHY§1266): thirteen marks of thirteen,
    the tape checked whole at the first run; the talk record held a second round by two readers in one run, and its
    rows go into the layout as leads under Lodestar's labels (K155, K158); the body a quest leaves is a character
    of its own. Next: round 33, EldenNet's own reader as the second reader of the record, the speaker's NPC param
    id beside each line number, one talk with subtitles off.
    Later (2026-12-12, K159; WHY§1265, WHY§1270): the rows are in the layout as leads (engine c492a384), on a merge
    of round 32. Round 33's reader reaches the record by the address of the layout's own item, passed in by the
    caller; the seventeenth Item waits for the commit that rules the fields confirmed.
    Round 33 (plan 16, the reader): built, package 0.1.0-lodestar.43 with the owner, 2026-12-12 (Lodestar's 180 and
    181; feat/lodestar 7e3a0140; WHY§1279 to WHY§1281). EldenNet's own reader reads the game's talk record through the
    layout's rows (leads), the static's address from the layout's own item; the report (schema 34) tells each pair of
    line number and speaker with the speaker's entity id and NPC param id, and the reader's frames' own cost; three
    talks, one without subtitles; the tape and the watch as second and third readers. Awaits the owner's run.
    Round 33 (plan 16, the reader): run 2026-12-18, reviewed (Lodestar's 182; WHY§1305 to WHY§1308). EldenNet's own
    reader read the talk record through the layout's rows in every frame; reader, watch and tape agree on every line
    and speaker; each line has its speaker's entity id and NPC param id; subtitles make no difference. A line's number
    is an id of the line. Ruled (K192; WHY§1309): the four fields confirmed by WHY§614's rule, in a commit of
    Lodestar's with the seventeenth Item; fade and the offer's rows stay leads. Next: round 34, the talk as Augur's own
    events (NativeTalkStarted and NativeTalkEnded with the record as a signal, NativeLineHeard with the line's id, in
    the probe build), held against the owner's presses, with the offer's rows, spoken_to and fade read through the
    layout; S7.11.d waits for the devkit's first check.
    Later (2026-12-18, Lodestar's 183; WHY§1320, WHY§1321): the confirming commit (feat/lodestar 632d3378) is merged
    into feat/vision (engine 3ee55233): the four fields confirmed in the layout, the talk's static the seventeenth
    Item. Round 34's plan is ruled (K196), the recording's schema kept at 1 only if the last release's reader skips
    the two new keys. Next: round 34's package (plan 17) for the owner.
    Later (2026-12-19, Lodestar's 185 and 186; WHY§1334 to WHY§1336): round 34 is built (feat/lodestar 8ddeefde) and
    merged into feat/vision (engine cd6c5f6f): the record's speaker and line in the snapshot, Augur's talk and a
    probe-only rule for a line heard, stepped on the reader's thread in plan 17 alone, the three leads read through
    the layout, the report's events (schema 35). The README was read and passed (K208); package 44 went to the owner.
    Run and reviewed the same day (Lodestar's 187 to 189; WHY§1338 to WHY§1340): Augur told three talks and eight
    lines as 22 events within two tenths of a second of two other readers, at 29 µs a step, and the game did not
    stutter. Ruled (K211): the six fields confirmed by WHY§614's rule; the offer's two parts become optional Items in
    Lodestar's confirming commit; within one step a line closes before its talk. The owner's correction: an NPC's own
    menu opened after each talk and the menus' kinds showed nothing for it, so the player is free again only at the
    offer's return (S11.1.b). Next: the confirming commit, then round 35, menus by family through the reader (an
    NPC's menu held open, a shop's page, the main menu, the map), with the talk told over at the offer's return.
    Later (2026-12-19, Lodestar's 191; WHY§1350): the confirming commit (feat/lodestar a5cd60ce) is merged into
    feat/vision: six fields confirmed, the offer's two statics the catalogue's eighteenth and nineteenth Items (19 items,
    42 classes, 116 fields), the snapshot's offer in `ui`, and a line's end before its talk's in one step. Built on it
    (engine 9000047b): the record's speaker counts as native talk in the conversation, as in Augur's world; the
    observer's 3 s start when the offer comes back after a talk, or 5 s after; and the talk key's target takes the
    character the game's offer is with, between the lock-on and the cone. Next: round 35 (plan 18, package 45), menus
    by family, under way; then the foes watch as round 36 (S14.3.f, WHY§1349).
    Later (2026-12-19, Lodestar's 192 to 194; WHY§1356): round 35 is built (feat/lodestar 4fd2b80e) and merged into
    feat/vision (engine 57203c26), its README read and given a go. In plan 18 alone the reader reads fifteen leads of the
    menus and the HUD's candidate (19 items, 46 classes, 131 fields, the new ones all leads), and the round tells a talk
    over twice, at the record's rest and at the offer's return. Package 45 is with the owner. Next: its results, then
    the foes watch as round 36 (WHY§1358).
    Later (2026-12-19, Lodestar's 201 to 203; WHY§1388 to WHY§1390): round 35 ran clean. By the reader the menus'
    number tells the families (subtitle in a talk; modal with held in an NPC's list, its pages and a shop's page; main;
    map), so round 34's "no bit for an NPC's menu" is withdrawn as a reading of the tape's. Three leads are kept under
    our names (menus.menu_up, menus.npc_menu, hud_leads.hud_state) and twelve dropped. Round 36 reads the three each
    frame through fades, a grace's seat and a death, with pictures of the game's window at its moments (O221).
    Later (2026-12-20, Lodestar's 209 to 211; WHY§1404): round 36 ran clean, with 39 pictures. They agree with the
    menus' bits for the map, its travel question, the main menu and its page, and the system page and its question; a
    grace's own menu read as a list does, and the bit named for a grace was never seen, so that name is in doubt.
    menus.npc_menu at all ones means a list is up; menus.menu_up is a weak lead now. Leads still.
    Later (2026-12-20, Lodestar's 221, K301; WHY§1436): the owner turned the rounds to the table's open fields (55 of
    116 confirmed, 15 leads, 46 not in the table). Focused rounds with tasks and a picture at each press, in the
    engine's order: the text and param tables at rest, then place and talk, the great foe with the combat fields, the
    sheet and settings, and the rest. The session fields are confirmed at their offline values only.
    Later (2026-12-20, Lodestar's 223 and 224, K303; WHY§1437): the first focused package (50) carries four jobs in
    one sitting and one verification, the tables by a survey walker of the probe's own, place and talk, the great foe
    with the combat fields, and the sheet; package 51 confirms through the corrected layout what they found.
    Later (2026-12-22, Lodestar's 242, K387; WHY§1551, WHY§1552, WHY§1554): package 51 confirmed the screens, the sheet,
    the gear, a great foe's bar and felled_by. The text tables were missed again, their shape in memory being another;
    the striker and the weapon in hand are leads. Package 52, a short one, takes these up.
    Later (2026-12-23, Lodestar's 272; docs/ops/probes/2026-11-22-l5.md; WHY§1611, WHY§1669): packages 52 to 54, up to
    round 42, brought the rest, each confirmed by EldenNet's own reader: the tables of texts and of numbers, the names
    of characters and places, the place and its area, who struck and who felled, and both sides of a hold. Merged in
    engine 2d69cc0e. A build to talk with needs no further read. A release needs one, the journey's number, which
    package 55 confirms.
    Done (audit of 2026-12-27): each field that the ten read groups in use need is confirmed on this build, 68 of them,
    and `lint --gal gal --for talk --release` passes; the journey's number came last, in round 43. The fields still open
    are optional and go with the parts that want them: who struck last and sleep (S13.1.a, S13.1.b), a banner and the
    names at the title (S14.3.a), company in one's world (S15.3.a).
### S10.2 EldenNet v0.1

- S10.2.a The launcher, the DLL load contract, and the offline and session gates [done]
  - refs: DESIGN§3, ARCH§4, ARCH§5, O5, WHY§711
  - gives: noted on 2026-11-28 (WHY§711): S0-C proves the game offline after EldenNet's start, since the wiki says
    anti-cheat off does not by itself keep it offline; the launcher's warning names the ban risk to the whole Steam
    account; the save backup copies every `*.sl2`, `*.bak` and `*.co2` in the save folder and warns when it finds none.
    Later (2026-12-11, WHY§1165), two leads from loaders read for context: a loader's profile can name another save
    file, so nothing of ours may assume the save's default name (the backup takes every save in the folder already);
    and a profile can turn online on, so the offline and session gates stay as they are.
    Later (2026-12-22, O230; engine 4db16c33, WHY§1603): the session gate asks a solo reading only of what the build's
    table carries, keeps a player set of one, and stays shut while a co-op mod is loaded, alone or not.
    Done (audit of 2026-12-27): the owner's evenings start from the launcher, and 23 ways a start can fail were forced
    in the stand-in game, each ending safely (WHY§1821). What only the real game can show, ten hours without a crash, is
    S10.3.a's.
- b The game-access layer: discovery, layouts, guarded reads, the eleven read groups, the degradation ladder [done]
  - refs: DESIGN§4, ARCH§6, O3, O27
  - gives: (audit of 2026-12-24) built, each group running on the fields its layout confirms and degrading without
    the rest. What is left is the layout itself: S10.1.m confirms its fields round by round, and
    `eldennet-engine lint --gal gal --needs` lists the ones a group still runs without.
    Done (audit of 2026-12-27): the layout's needs are all confirmed (S10.1.m), and the owner's evenings run on it. The
    group for statuses stays off until S13.1.b has read them in the game (O40).
- c The reader (EldenNet's own thread since O101; the game-thread task before), the world snapshot, and Augur, the event engine, with golden files [done]
  - refs: DESIGN§5, DESIGN§6, ARCH§8, O101
  - gives: Augur v0.1 built on 2026-11-20 (S10.1.a's part 11, WHY§222 to §226), with three synthetic routes' goldens;
    the task and snapshot in parts 4 and 6. What C12 (S10.3.a) still needs: three recorded routes of the owner's game,
    redacted so they may be committed, each made a route with `golden update <recording>`.
    Since 2026-11-22 (O101; Lodestar's L4, engine 3f65014) the task closure is stepped on EldenNet's own reader thread
    (T2), about 30 times a second with a snapshot about 10 times a second, and a v1 start registers nothing in the game.
    Done (audit of 2026-12-27): all three run in every evening of the owner's. The three recorded routes for C12 are
    S10.3.a's, as its title says.
- d The banner, the debug view, recording and replay [done]
  - refs: DESIGN§14
  - gives: the banner as a GraceUI notice and the F11 debug view built on 2026-11-20 (S10.1.a's part 12); recording and
    replay built in parts 6 and 9. Still to join (found by S10.1.i's fold): the F11 view shows en-core's changes, not
    Augur's events with their audiences, which DESIGN §14's F11 list asks for. Joined on 2026-11-20 (engine 2f2f843):
    Augur's last ten events with their audiences, then en-core's last five changes, checked on the fake game with
    GraceUI's test build (WHY§272).

### S10.3 v0.1's exit checks

- needs: S10.1, S10.2, S10.4
- S10.3.a Golden events over three routes; no crash in 10 hours and 20 forced fail-closed launches; the unknown-build banner; the task's cost; dormancy in multiplayer
  - refs: DESIGN§16.3, DESIGN§1.3
  - gives: the task's cost is the reader's since O101 (audit of 2026-12-05): v1 reads on EldenNet's own thread and
    registers no game task, so C3 measures the reader and the overlay.
    Later (2026-12-24, engine ebd92195, WHY§1820, WHY§1821): the forced fail-closed launches are done in the stand-in game, 23
    of them, and with them C2's banner for an unknown build. Left: the three routes and the ten hours in the real game.
    Later (2026-12-25, WHY§1906): a game closed while a thread of a DLL's opens a file no longer ends as a crash; the
    stand-in game closes six so in every run (engine 5259379e).
    Later (2026-12-26, WHY§2020): a crash's record keeps the calls that led there, as program file and offset, since
    the owner's first start of prealpha.14 ended by itself at a place that none of us could explain.
    Before the first golden recording of the real game is committed, the owner is told (the capture plans' point 17).
- b The read-group self-tests, the matrix's v0.1 rows (with S0's third-party rows not yet run), and the patch drill if the JP build's layout is ready
  - refs: ARCH§12.4, O91
- c Every CI stage but the eval (from v0.2) gating, and signed builds for testers
  - refs: O276, ARCH§12.1, WHY§2015
  - gives: Later (2026-12-26, WHY§2015): the packer takes no file that doesn't say whose it is or whose checksum is
    wrong. Whose name signs the programs waits on O276.
    Later (2026-12-27, O276): nobody's. The programs stay unsigned, for good; what is left of this part is the CI's.
- d One hook library in the process, GraceUI's; EldenNet's imports and symbols free of any; two consumers each way round; a second GraceUI copy idling [done]
  - refs: G15, GraceUI:DESIGN§10, WHY§581, WHY§583, WHY§590
  - gives: on 2026-11-24, with Grace (the owner's request): dll_checks.py (no hook library's symbol, imports against a
    reviewed list); the fake-game cases -second-copy and -second-copy-first (a second GraceUI copy idles, installs no
    hook and is named once; EldenNet and another mod stay on the active copy; engine 08fef7a, merged at 4c5632d) and
    -unbound (two consumers each way round, with the package cases A1 to A4 by hand); GraceUI's own cases of a mod
    beside a second copy and its hook leads (S11.2.ax). Left: the hook-lead check in EldenNet's case, with the move
    to GraceUI 0.2.36. Done the same day at GraceUI 0.2.38 (engine dc601a3, merged at 6930988; WHY§590): at every
    report the active copy's six hooks each lead into its own detour and module, and the idle copy answers none; a
    mutation of the report fails both cases. With GraceUI's own copy idle, its notice now names the copy in use.

### S10.4 GraceUI 0.1 Host

- refs: G15, GraceUI:DESIGN§2.9, GraceUI:DESIGN§10
- S10.4.a graceui.dll as the host: Dear ImGui 1.93.0's DX12 and Win32 backends with MinHook 1.3.4 (O25 as changed 2026-11-16), Present, the window procedure with the WM_CHAR surrogate pairing, DInput and XInput, capture and masking [done]
  - refs: O25, GraceUI:DESIGN§2.2
  - gives: the render half built on 2026-11-16 (GraceUI's branch feat/host): the build tree with both libraries
    pinned, the start, the five hooks on the swap chain and the queue, and the render path, passing the harness's
    checks under Wine on software Vulkan (WHY§113 to §117). The input half followed the same day: the window
    procedure filtered by a subclass, with surrogate pairs and the IME; DirectInput and XInput masked while a
    holder has the controls and until a closing press is released; the holder and the player's exit as pure rules
    (WHY§126 to §133). In game, S4 checks what Wine could not show (WHY§133).
- b The anti-cheat check and the notice-only mode, the single-instance guard, and ABI 1 as a preview [done]
  - refs: GraceUI:DESIGN§13
  - gives: built on 2026-11-16 (GraceUI's feat/host): `graceui.h` with ABI 1's first table (connect, notices;
    the other slots answer "not yet"), the consumers' helper and a first example mod, a second copy idling, and
    the anti-cheat check before anything is returned, a hit leaving notices only (WHY§134 to §139).
- c Panels, checked draw lists, textures at load, faces and glyph tables, notices, and the player's exit [done]
  - needs: a
  - gives: built on 2026-11-16 (GraceUI's feat/host): panels on five layers, draw lists checked and handed over
    through a triple buffer, textures and faces registered before a mod's first draw list and baked into one
    atlas, notices in the Grace look, input for a panel through the holder, and world-state providers; a second
    example mod draws through them in the harness (WHY§140 to §147). The fonts' folder ships from 0.6, as §10 has
    it; until then notices fall back to Dear ImGui's own font.
- d EldenNet's banner as a notice and its F11 view on a headless Dear ImGui, submitted as a panel; our example consumer in the harness [done]
  - needs: c
  - gives: from 2026-11-17 GraceUI's side is the Grace session's (handover-2026-11-17): a helper that turns Dear
    ImGui's draw data into GraceUI's draw lists, an example of the banner and the F11 view, and two consumers at once,
    each way round. F11 comes through GraceUI's hotkeys, brought forward from 0.2 into 0.1. EldenNet's side is the
    spike plan's part 12, built after them. "In CI" became the harness run in the session: neither repository has
    workflows, by the owner's choice. Done on 2026-11-20 (GraceUI feat/host f51bcc7, D155, D156): hotkeys and a first
    `poll`, the header-only helper `graceui_imgui.hpp`, the example `hello-debug-view` beside `hello-notice`, each
    loaded before and after GraceUI, 106 harness checks passing on both toolchains; what EldenNet must do is GraceUI's
    `docs/eldennet-changes.md` §17 and §18. EldenNet's part 12 started the same day. From part 12's run, GraceUI's D164
    and D165 (feat/foundations 3f1352b, 2026-11-20): GRACEUI_UNBOUND for a hotkey that did not bind, graceui-sys's
    installed flag and STOP_IF_ABSENT, and GraceUI's build writing graceui.toml; EldenNet moves its pin there
    (eldennet-changes §20).

## S11 v0.2 First words

- needs: S10
- refs: DESIGN§16.2, GraceUI:DESIGN§10

### S11.1 The spikes for v0.2

- refs: DESIGN§16.1
- S11.1.a Spike S4, input, and S0-E's input half, in game
  - refs: GraceUI:D175, O94, WHY§438, WHY§549, WHY§566, O101, O106, O113
  - gives: GraceUI's side built on 2026-11-20 with S10.1.g's (run B: 60 s of typing in the observer's panel, a held
    key across the menu's open, a pad's close). Until R1 gets our task running, the movement row is the owner's word
    and GraceUI's counters (messages passed while held, DirectInput and XInput states masked); EldenNet's recording
    measures it once the task runs. The talk key is one key, T by default (O94, 2026-11-21; no published default
    layout binds it, WHY§277), so S4 also presses T in game in the default layout and checks the game does nothing.
    Its second round's pad checks (the chord's 150 ms, 0.4 s and tap, that D-pad Up then View is free in the game, the
    late View opening the map, the Steam Deck) run on testers' machines: the owner tests with keyboard and mouse only
    (2026-11-22; GraceUI's D205, WHY§350). Since the first conversation (2026-11-22, WHY§438), the skip hotkey, Tab by
    default, is masked from the game whenever it is bound, since GraceUI's hotkeys have no pause: S4 also checks that
    the game does not need Tab, and if it does, the skip takes another default.
    Since O101 and O106 (2026-11-21 and 22), EldenNet's own reader measures the movement row once a ready start
    (S10.1.m) lets it run; until then the row rests on the owner's word and GraceUI's counters.
    In spikes.5 and spikes.6 (2026-11-23 and 24) S0-E passed in all five runs, and the typing row held 60 s twice with
    nothing passed to the game (WHY§549, WHY§566). Left: T and Tab, movement, the Steam keyboard, Proton, and the pad
    rows on testers' machines.
    Since O113 (2026-11-23) the box never takes the mouse, so the camera still turns with it while the player types:
    S4's camera drift row now means drift while the mouse is still.
    Status on 2026-11-27: active, not waiting. Half of it has passed in the owner's runs, but no package's steps hold
    the T press in the default layout (O94) or the Tab check (WHY§438): the next spikes package adds both, and the
    part waits on the owner again once it has them.
    Changed the same day: a check through EldenNet cannot show either, as EldenNet binds T and Tab on its main path
    and GraceUI masks a bound key from the game. Guides to the default keyboard layout disagree about Tab. So the
    owner is asked to press both in the game without mods, in its default layout, on foot and in its menus.
    Changed on 2026-11-28 (WHY§706): the owner is not asked. The wiki lists T as Sort Items in the menus and no use of
    Tab, and patch 1.12 changed the starting layout; the game's own key tables (`KeyAssignParam`), read by a DataPiler
    job once DataPiler lists them, settle both keys for the field and the menus.
    The same day the owner chose `V` as the talk key's default (O152) and a modifier beside each key (O150, asked of
    GraceUI, then postponed by the owner), and round 22 (O151) has the owner press T, Tab, V and B on foot and in the menu, nothing masking them.
    DataPiler 0.2.42 lists the key tables, read under its `key_layout` label (DP37; WHY§719), and job en-0045 goes to
    the owner with it: the three typed key tables and the menu's, numbers only.
    Read on 2026-11-28 (WHY§720): Tab, B and F5 are in no default binding; V and T are fixed menu keys in the 1.12
    layout alone. So the talk key's default goes back to the owner (O153), who decides after round 22's presses.
    Round 22 run on 2026-11-29 (WHY§741): T, Tab, V and B did nothing on foot and in the menu, in the owner's layout.
    The owner chose `B` (O153), free in every layout's field and menus; built in v0.3's ninth slice.
    Built on 2026-11-29 (engine af4968c, merged at 85db2c6; WHY§750): `B` the default, the hint and the docs; a
    player's own binding stays theirs.
    Planned, not active (audit of 2026-12-05): the rows left (movement, the Steam keyboard, Proton, the pad rows) wait
    on S10.1.m's ready start and on testers' machines; no package holds them for the owner.
- b Spike S3, the talk observer, and the pilot persona's S6, in game [done]
  - needs: S10.1.m, S10.1.c
  - gives: Status on 2026-11-27: planned, not waiting. There is no package for the owner to run: the build's layout
    has no fields for the HUD, the talk pop-up or the talk camera, which are leads alone, and S6's core flags are
    S10.1.c's, which waits on S10.1.b.
    Since then (audit of 2026-12-05) Lodestar's rounds 26 to 28 look for S3's signals in the layout (a spoken line's
    bit, now `subtitle`, and who is spoken to), for the native talk (WHY§848, §917, §962, §1005).
    Later (2026-12-19, Lodestar's 189; WHY§1340): the talk record rests when the lines end, but an NPC's own menu can
    follow, and the menus' kinds show nothing for it; the player is free again only when the offer to talk returns.
    The observer's free time is to start there, not at the record's rest, once round 35 has read the menu's own signs
    (a candidate for the HUD's state among them) through the reader.
    Later (2026-12-19, engine 9000047b; WHY§1350): built ahead of round 35. The record's speaker counts as native talk,
    and where the offer is read the 3 s start once it comes back after a talk, or 5 s after. The box still fails closed
    on the HUD, which 2.7.2.0's table does not place: round 35's HUD candidate is what can open it in game.
    Later (2026-12-19, Lodestar's 203; WHY§1389): round 35 read the menus' number as modal with held through an NPC's
    list and its pages, and kept a lead that tells the list from a page under it. The offer's return stays the free
    signal, but the offer also shows in the main menu, so it never means on its own that no menu is up. The HUD's
    candidate held (hud_leads.hud_state), a lead until round 36 reads it through fades, a grace's seat and a death.
    Later (2026-12-20, Lodestar's 209; WHY§1404): through round 36, hud_leads.hud_state's low two bits held steady at
    3 in play, 0 under a list, the map or a page, 1 under the main menu, and 2 under a grace's yes-or-no question.
    Still a lead; nothing opens the box on it yet.
    Later (2026-12-24, WHY§1748; audit of 2026-12-26): S3's observer has passed, and the box opens in the owner's
    sessions since play.6. Left here: S6 for the pilot's own flags.
    Done (audit of 2026-12-27): S6 for the pilot goes the way of everybody's steps. A number is read whether verified or
    not (O209), the log says when play bears it out (WHY§1701), and S14.1.a marks it verified.
- c X1, voice in a bottle: candidate models against the prompt, offline, with its test questions [done]
  - refs: NPC§12.2, ARCH§12.3, O139, O140, O141, O142
  - gives: Status on 2026-11-27: next. It runs offline and needs nothing but a model to call; it chooses the
    models.toml the game lacks (S11.4.a's second slice). Built: the two personas X1 names, the pilot and the test
    persona, and the eval with mock and recorded models (S11.3.e). Left: the eval's live models, which it refuses so
    far; the three X1-only register fixtures (NPC §12.2); both personas' test questions as scenarios; the
    positive-wording arm; the two 4B local models; and a cloud key, asked for through the session's credential form,
    or a run by the owner.
    Decided on 2026-11-27 (O139 to O142): the design's two candidates and alternates, with the 4B pair, all run on the
    owner's own servers through LLM Jobrunner. EldenNet's eval exports X1's turns as Jobrunner jobpacks and imports
    its results; no key here and no cloud call; a $5 cap for any cloud run; the Engine session scores the test
    questions and presents the results. Being built on 2026-11-27 (engine wip/x1).
    Built the same day (engine 656b17b to cc57a7a, merged into feat/engine; WHY§673 to §680): the three register
    fixtures, both personas' test questions (six each, asked at a first meeting, three repeats), five voice sets of 50
    turns, the positive-wording arm on the three built prompts, and the eval's Jobrunner export (three jobpacks, 536
    runs a server) and import (per server and model: C10, the word cap, the pager's cuts, openers, tics, contract
    breaks, the archaic share, first token and tokens a second). The package went to the owner the same day. Left:
    the owner's run, the Engine session's scoring, then models.toml (S11.4.a).
    The owner ran X1 on 2026-11-29 and it was scored twice: C10 met by both models, the test questions' leaks counted
    (7 of 36 for the 26B model, 2 for the 31B), narration counted beside C10 (WHY§763, §803, §809, §844). Its packs
    are kept for the re-measure after M2 (WHY§845). Left (audit of 2026-12-05): the choice of models, and models.toml.
    Later (2026-12-07, O214): the choice weighs image input, so that one family may serve dialogue and the `vision`
    slot where it passes both X1 and the vision bench V1 (S14.1.o).
    Later (2026-12-07, WHY§1148): X1's third run, on packs with M2's knowledge lines and the Recall line: C10 met by
    both models again, and no test question leaks (0 of 36 in either). With C11 and C14 (WHY§1149, §1150) the 31B
    model is ahead: it meets C10 and C11 and every C14 gate but judged impossible knowledge, over by one reply; the 26B
    misses C11 by two replies and C14's cued raise. Left: the choice, with V1 (S14.1.o).
    Later (2026-12-22, engine 4dad5338; WHY§1567): `models.toml` is written on this evidence and ships in the DLL; its models are decided (O229).
    The owner took it the same day. Left: the first word's time over OpenRouter with the owner's key before a release.
    Later (2026-12-24, WHY§1717): measured, and every aim met: a first page after 0.67 s in the middle and 0.82 s at
    the 90th percentile, a quick line after 0.34 s and 0.42 s, of 20 answers each.
    Nothing is left here (audit of 2026-12-26).
- d X3, latency in game
  - needs: S10.1.m, S11.1.c
  - refs: O128
  - gives: Status on 2026-11-27: planned, not waiting. It needs a conversation in the real game, so S10.1.m's ready
    start (the target rules read the HUD, teams and distances), and the models X1 picks. Its tool is ready: System ›
    Traces at the 90th percentile (engine 1ee7d14 and 4058eb0; O128).
    Later (2026-12-26): measured in the owner's session with prealpha.13, on servers of their own: 26 replies shown,
    the first page after 1.65 s in the middle and 2.39 s at the 90th percentile. C5 asks 2.5 s in the middle of a
    local server, so that is met. Left: a session over the cloud preset, whose bar is 1.6 s and 3.0 s, and which has
    been timed outside the game alone (S11.1.c); then again on the matrix at v0.6.
    Later (2026-12-27): with prealpha.17, on the owner's own servers again: 27 answers, 2.6 s in the middle and 3.9 s at
    the 90th percentile. C5 asks 2.5 s in the middle of one's own server, so that evening stood a tenth over it.
    Planned, not active (audit of 2026-12-27): left is a session over the cloud preset, which needs a tester with a key.

### S11.2 GraceUI 0.2 Foundations (0.1 before G15)

- S11.2.a Tokens, the protocol, the page descriptions, the web shell, and the fake host for any space, with fixtures [done]
  - refs: G3, GraceUI:DESIGN§9.2
  - gives: split on 2026-11-20 into e to l, each built and tested on its own (the Grace session's plan).
- b For spike S4: GraceUI's menu on F5 drawn in game by GraceUI's host, with one page of GraceUI's own (GraceUI > Menu) [done]
  - needs: i, l, S10.4
  - refs: G15, G20, GraceUI:D115, GraceUI:D167, GraceUI:D169, GraceUI:D171, GraceUI:D174, GraceUI:DESIGN§2.9, GraceUI:DESIGN§3.16
  - gives: the ABI's remaining slots typed (register_pages, publish, answer, poll's protocol kinds); the menu as an
    input holder with its close routine; harness screenshots, the frame cost and the atlas size, for S4 and the
    owner's look review. The page is GraceUI > Menu (ui.scale, ui.menu.theme: GraceUI's own settings, GraceUI:D115), agreed by
    the two sessions on 2026-11-20 in place of Behaviour > Pacing, an EldenNet page since G20; S4 checks input, which
    either page serves.
    S4's page in game done on 2026-11-20 (GraceUI feat/foundations ade807c, D167): F5 opens GraceUI > Menu as the
    holder of kind menu, laid out and tessellated on GraceUI's own thread, the present thread lending the newest list
    and allocating nothing; under Wine on lavapipe the atlas is 1024×2048 (baked in 25 to 41 ms), the page 2,752
    vertices and 4 commands, the present thread's own work a median of 0.15 ms at 1920×1080 and under 1 ms at p99 at
    640×360 (WHY§229); screenshots went to the owner for the look review (d). Next: the ABI's protocol slots
    (register_pages, publish, answer, poll's protocol kinds), mapped onto grace-serve's SpacePort.
    The protocol slots and the server in graceui.dll done the same day (GraceUI 959d4ec, D169): register_pages, publish,
    answer and poll's watched, unwatched and command events, callable from any thread of a mod's, a command unanswered
    in 10 s answered internal; the server started on GraceUI's thread while a space asks for the browser view, never in
    notice-only mode. EldenNet's steps for T6 are GraceUI's docs/eldennet-changes.md §23, its status lamp §24. Next: the
    menu showing a mod's space. GraceUI's D170 the same day (c781a85), from EldenNet's part 12 second run: no Direct3D DLL
    imported, the imports reviewed, and graceui-sys's installed set on the by-name path (WHY§231, §232).
    The menu showing every mod's space done the same day (GraceUI feat/foundations 430e8d4 to 0fc1033, D171): F5's
    menu shows every space registered for the game's view, mods' first and GraceUI's own last, with GraceUI's
    categories at a mod's rail's foot and a switcher from two mods' spaces; it watches the open space's settings topic
    as a view does, and its commands reach the mod with a reply handle and the 10 s deadline, a refusal's words shown
    under the row. Harness scenarios menu, pages and menu-space. With it GraceUI 0.2.0 is complete (D174) but for d,
    the owner's look review (WHY§237 to §239).
- c The protocol, lint and contrast tests; the frame cost, the atlas size and the ABI round trip [done]
  - gives: merged into e to l and b on 2026-11-20, each part with its own tests.
- d The owner's look review of the in-game menu, from screenshots [done]
  - needs: b
  - refs: G1, GraceUI:D177, GraceUI:D178
  - gives: first answers on 2026-11-20 from screenshots: a larger default size (GraceUI's D177, ui.scale 1.25) and a
    slider's margin, built in GraceUI c4ada9f; GraceUI's G31 (the pointer) and G32 (quieting a mod's notices) put to
    the owner. It stays waiting until the owner has looked at the new screenshots. The pointer (GraceUI's G31, decided
    2026-11-20): our own Grace pointer, still, built as D178 in GraceUI 67fa60f. G32 decided the same day, as
    recommended, and built as D181 (S11.2.o).
    The look review's pictures made and put to the owner on 2026-11-21, as a private page: GraceUI's own pages, the
    demo space and EldenNet's pages as of engine 8008dd1, in game under the D3D12 harness and in the browser, with nine
    things to judge (WHY§294). Approved by the owner on 2026-11-21, as drawn (GraceUI's D201, a dated note on G1).
- e Tokens: tokens/grace.toml, its build step (CSS custom properties and a C++ header), the contrast check and the no-loop lint; 0.1's notices drawn from the header [done]
  - refs: GraceUI:DESIGN§3.15, GraceUI:D108, GraceUI:D157
  - gives: built on 2026-11-20 (GraceUI feat/foundations 2ae00d0): tokens/grace.toml, tools/tokens/build.py with the
    contrast, type-minimum and no-loop checks, web/src/tokens.css and the grace-tokens header; 0.1's notices draw from
    the header, and the 106 harness checks still pass (WHY§212).
- f The bridge protocol: one schema, generated C++ and TypeScript types with a drift check, grace-protocol's round trips, golden frames and a frame fuzzer [done]
  - refs: GraceUI:DESIGN§6, GraceUI:D108, GraceUI:D55, GraceUI:D159
  - gives: built on 2026-11-20 (GraceUI feat/foundations beef3ee): one schema,
    src/grace-protocol/protocol.toml, with the framework's envelope, kinds, errors, limits, settings description and
    commands; a generator for checked C++ types and web/src/protocol.ts; grace-protocol on nlohmann/json 3.12.0; golden
    frames, round trips and a clean fuzzer. EldenNet's own topics and commands join the schema as its pages are built
    (S11.4). A risk for S4 to measure: the bridge's budget for EldenNet's largest payload (WHY§213).
- g The server's pure core: the HTTP/1.1 head parser and writer, the WebSocket handshake and frame codec, and the Host, Origin, Fetch Metadata and cookie checks, fuzzed [done]
  - refs: GraceUI:DESIGN§7.2, GraceUI:DESIGN§7.6, G30, GraceUI:D158
  - gives: built on 2026-11-20 (GraceUI feat/foundations 630639d): grace_serve_core, pure: an incremental head
    parser, the response writer with §7.2 item 10's headers on every response, the Host, Origin, Fetch Metadata and
    cookie checks, the WebSocket handshake with our own SHA-1 and Base64, and a strict RFC 6455 frame codec; 48 unit
    cases under the sanitizers, a chunking differential, the RFC vectors and two clean fuzzers. For EldenNet's launcher
    as a later host (G29): the cookie and ticket are 32 random bytes in base64url, and the loopback origin is always
    http://127.0.0.1:PORT, localhost and [::1] redirected there (WHY§214).
- h Page descriptions: their format, grace-pages, GraceUI's own space and the demo space with fixtures, the settings descriptions and the page lint [done]
  - needs: f
  - refs: GraceUI:DESIGN§2.5, GraceUI:DESIGN§6.9, GraceUI:D79, GraceUI:D115, GraceUI:D160
  - gives: built on 2026-11-20 (GraceUI feat/foundations 23430fa): page data as protocol types; a space as one TOML
    file (GraceUI's own six pages and eight settings, and an invented demo space using every setting type);
    tools/pages/build.py, which checks a space against the schema and by the page lint and writes the fixtures. EldenNet
    writes its space in the same form and lints it from a pinned GraceUI (GraceUI's docs/eldennet-changes.md §19, for
    S11.4.a).
- i The server library, grace-serve: sockets, threads, the files graceui.toml lists, the ticket and per-space routing, as one library; the security suite with two spaces (invariants 4 to 6) [done]
  - needs: f, g
  - refs: G4, G17, G29, GraceUI:DESIGN§7.2
  - gives: built on 2026-11-20 (GraceUI feat/foundations ce4d0d4, 5631bf0): sockets on two threads, the listed web
    files, the cookie and ticket, and per-space routing (Server::add_space, SpacePort); the security suite, 35 cases
    over real loopback sockets with two spaces, passing under the sanitizers and under Wine; graceui.toml a shared
    golden the server's reader parses. How EldenNet's launcher links it (G29): GraceUI's docs/eldennet-changes.md §22.
    Since D172 (protocol 1.1) an empty batch past a gap clears a stream in every view, and since D173 a destructive
    command without its confirmation is refused (WHY§238, §239).
- j The fake host for any space, grace-dev, on fixtures and scripted time [done]
  - needs: h, i
  - refs: GraceUI:DESIGN§9.2
  - gives: built on 2026-11-20 (GraceUI feat/foundations 0ca834c, D168): grace-dev serves spaces on the real
    grace-serve (the built-in ones and an author's folder, each checked as register_pages checks), with a settings
    store, fixture topics, every command answered once, and scripted time; `--dump` prints a page's in-game structure
    without Windows. EldenNet previews its own pages with it (GraceUI's docs/eldennet-changes.md §26). GraceUI's own
    pages have invented sample states for it (fixtures/graceui/topics.json).
- k The web shell: Preact and TypeScript, the rail, top bar, search and page parts; budgets, the bundle and CSP scan, a reproducible build [done]
  - needs: e, f, h
  - refs: G3, GraceUI:DESIGN§4.2, GraceUI:DESIGN§7.5
  - gives: built on 2026-11-20 (GraceUI feat/foundations 356572e, D166): the browser view, which a real Chromium under
    Wine loaded from graceui.dll's own server and drew the demo space with, no request outside its origin. Since
    D172 and D173: a refusal's words (result.detail), cleared streams, confirmations for destructive commands, and
    pages joining in their increment (GraceUI 0.2 shows Menu, Browser view and About).
- l The in-game views, grace-view and grace-draw: layout, focus and search, tessellated with the tokens; golden vertex lists and one parity golden against the web shell [done]
  - needs: e, h
  - refs: GraceUI:DESIGN§3.16, GraceUI:DESIGN§9.3, GraceUI:D162
  - gives: built on 2026-11-20 (GraceUI feat/foundations 7c69f93): grace-view lays out the frame and one page with
    the tokens into a display list, with keyboard and pad navigation and settings search, each change a ready
    settings.set or settings.reset; grace-draw tessellates it into ABI 1's draw lists, so the menu passes the same
    checker as a mod's panel (the Menu page at 1920×1080: 2,720 vertices, 4 commands, no allocation on a second
    frame); 20 tests with golden structure dumps. Editing text, secret and key settings in game, and drawing
    components, wait for v0.6 (GraceUI D57); S4's page needs neither.
- m GraceUI's settings kept between sessions, in its folder's user\settings.json, only values that differ from their defaults [done]
  - refs: GraceUI:D179, GraceUI:D84
  - gives: built on 2026-11-20 in GraceUI 0.2.2 (feat/foundations 1e33a46), at the owner's go-ahead; a release folder
    carries no user\ folder (the manifest skips it). Wanted before testers get v0.2 (S11.5).
- n The display at connect and in an event of its own, and faces baked at the content scale (ABI 1.2) [done]
  - refs: GraceUI:D180, O93
  - gives: built on 2026-11-20 in GraceUI 0.2.2 (1e33a46, proposal 0004): the connect's answer carries ui.scale, its
    default and the display's size; GRACEUI_EVENT_DISPLAY (10) comes after warm-up and after each change, with the
    content scale ((H / 1080) × ui.scale / its default, O93's rule with no constant) and the scale the faces were baked
    at (WHY§252 to §254).
- o Quiet notices: a switch per mod on GraceUI's Installed mods page, which joins in 0.2 (GraceUI 0.2.3) [done]
  - refs: GraceUI:D181, GraceUI:D173
  - gives: decided by the owner on 2026-11-20 as GraceUI's G32 (a), and built the same day (GraceUI 32ab1ed): a quiet
    mod's notice is still answered ok and kept on the page, not drawn over the game, and the switch is kept between
    sessions. The harness's "quiet" scenario on both toolchains, the view and web tests, and the quiet store's unit
    tests (WHY§259 to §262).
- p The in-game menu by mouse: clicks, a dragged slider and the wheel (GraceUI 0.2.4) [done]
  - refs: GraceUI:D182
  - gives: built on 2026-11-20 (GraceUI feat/foundations e93151e), from GraceUI's own roadmap, no decision needed;
    EldenNet's pages in the menu take the mouse with nothing to do.
- q The security review's fixes, before testers get v0.2 (GraceUI 0.2.5) [done]
  - refs: GraceUI:D183
  - gives: an independent review on 2026-11-20 (one read-only reviewer, given the code and the rules, probing a live
    grace-dev) found the wire layer sound and six faults higher up: the anti-cheat world-state flag only logged and the
    60 s module re-check missing (now either closes the browser view's server for the session); a destructive action
    without its confirmation (register_pages now refuses one); the reserved space id and topic name; a third WebSocket
    superseding a view before its ticket was shown; settings publications not held to the registration (secrets masked
    to "set" or ""). Open: telling a space which view sent a command (GraceUI DESIGN §7.3), an ABI 1 addition before
    the home network's pairing (WHY§264, §265) (the view: done in GraceUI 0.2.25, D224; the pairing: S11.2.al). Built on 2026-11-20 (GraceUI feat/foundations 8d45b20): 185 harness
    checks on both toolchains, the anti-cheat flag and re-check scenarios among them; no change to the ABI.
- r A mod space's state components drawn in game: key-value and check lists, stat tiles, a computed sentence (GraceUI 0.2.6) [done]
  - refs: GraceUI:D184, GraceUI:D171
  - gives: built on 2026-11-20 at EldenNet's request (GraceUI feat/foundations 51091c7), no change of the ABI or the
    page data: the menu subscribes to the open page's topics as a browser does, and the registry keeps a topic's
    newest state while any view watches it (WHY§271). The other five requests of EldenNet's first pages are GraceUI's
    proposal 0006 (G33), put to the owner and EldenNet the same day.
- s Five additions to mods' pages: a block's field, an empty-state text, a newest-first log tail, a space's greyed pages, shortcut rows as controls (GraceUI 0.2.7) [done]
  - refs: GraceUI:D185, GraceUI:D186, GraceUI:D187, GraceUI:D188, GraceUI:D189
  - gives: proposal 0006 (G33), decided by the owner on 2026-11-20 ("Agreed to proposal 0006") with EldenNet's
    per-page greying, and built the same day (GraceUI feat/foundations beca859), no change of the ABI. EldenNet's
    pages take them as each slice is built; Home and System are reworked to use them in a later slice (WHY§273).
- t The browser view's rail and tables match the game's (page-less categories hidden, column gaps, a one-line top bar), and a page-shots harness scenario for look reviews (GraceUI D191) [done]
  - refs: GraceUI:D191, WHY§278, WHY§279
  - gives: found and done on 2026-11-21 (GraceUI feat/foundations c397464, no change of the ABI) while making the
    owner's "Decisions in pictures" page from EldenNet's pages as built (engine 80ef2fe), in both views.
- u Row actions, pickers from a topic, row secrets and small forms for mods' pages: proposal 0007 (G34) built (GraceUI 0.2.8) [done]
  - refs: G34, GraceUI:D192, GraceUI:D193, GraceUI:D194, GraceUI:D195, GraceUI:D196, O95, WHY§281
  - gives: decided by the owner on 2026-11-21 (O95's words) and built the same day (GraceUI feat/foundations 0738fa3),
    protocol 1.2, ABI 1.2 unchanged. Row actions and the row secret are declared on a table's block in the page data,
    not as columns in a topic's body (WHY§281); how EldenNet uses them is GraceUI's docs/eldennet-changes.md §41.
    In game, focus now stays on its element when a topic's body arrives. EldenNet's AI pages take them in the next
    slice (S11.4.a).
- v A row secret's refused and none states, the changed mark from the space's own list, no empty default printed (GraceUI 0.2.9) [done]
  - refs: GraceUI:D197, GraceUI:D198, WHY§288
  - gives: asked by EldenNet's third pages slice and done on 2026-11-21 (GraceUI feat/foundations a1d8f78), protocol
    and ABI 1.2 unchanged. EldenNet's next pages slice uses them: "none" for a server that needs no key, "refused" for a
    key the provider refused, a picker in the `changed` list only when the player picked a model, and "Default: the
    preset's model." in its help (GraceUI's docs/eldennet-changes.md §42).
- w A picker's empty default reads Default, in both views (GraceUI 0.2.10) [done]
  - needs: d
  - refs: WHY§294
  - gives: found by the owner's look review (S11.2.d), whose pictures of EldenNet's per-job model pickers showed them
    blank; GraceUI's D199 draws an empty default as "Default" and offers it first. Done on 2026-11-21 (GraceUI
    feat/foundations 913a0e2), protocol and ABI unchanged; nothing for EldenNet to change (GraceUI's
    docs/eldennet-changes.md §43).
- x Sections as cards: a chip, a live status and a section's own actions, for AI › Models' card per job (GraceUI's
    proposal 0008; GraceUI 0.2.12) [done]
  - needs: w
  - refs: PAGES§4.6.2, G36, GraceUI:D202, WHY§298
  - gives: put to the owner on 2026-11-21 as GraceUI's G36 (Open): three optional fields on a section, a static chip
    (the slot id), a status from a state topic (a dot and a word in the lamp's tones) and one or two actions of a
    header action's shape ("Prepare lines now"); protocol 1.3, ABI unchanged. Recommended: all three. EldenNet's
    AI › Models then moves its jobs from the settings block under the Jobs table into one section per job.
    Decided by the owner on 2026-11-21, (a) all three, and built the same day as GraceUI's D202 (0.2.12, protocol 1.3,
    ABI 1.2 unchanged; feat/foundations a9aac78): `chip`, `status` {topic, field} and `actions` on a section, page data
    using them at `"minor": 3` (GraceUI's docs/eldennet-changes.md §45). EldenNet's next pages slice uses them.
- y A row secret's line in game only when a row takes a key (GraceUI 0.2.11) [done]
  - needs: v
  - refs: GraceUI:D200, WHY§297
  - gives: asked by EldenNet's fourth pages slice, where every row of a local server read Not needed and the line
    "Key: set in the browser view." still showed. Done on 2026-11-21 (GraceUI feat/foundations 75cc11a), all checks
    passed; nothing for EldenNet to change (GraceUI's docs/eldennet-changes.md §44).
- z The browser view paces every frame it sends, subscriptions included (GraceUI 0.2.13) [done]
  - needs: x
  - refs: GraceUI:D203, WHY§300, WHY§301
  - gives: asked by EldenNet's fifth pages slice, whose AI › Models reads 14 topics and could lose one right after
    connecting. The server's limit stays (every frame counted, 20 a second, the rest dropped unread); the web transport
    now sends subscriptions, unsubscriptions and commands through one queue, in order, at 16 a second, and an
    unsubscription of a subscription still waiting takes it back. Done on 2026-11-21 (GraceUI feat/foundations
    162148f), web only; nothing for EldenNet to change (GraceUI's docs/eldennet-changes.md §46).
- aa Pad chords for mods' hotkeys (GraceUI's proposal 0005; GraceUI 0.2.14, ABI 1.3) [done]
  - refs: G35, O95, O11, NPC§5.6, GraceUI:D204, GraceUI:D205, WHY§349, WHY§350
  - gives: decided by the owner on 2026-11-21 (O95; GraceUI's G35) and built on 2026-11-22 (GraceUI feat/foundations
    a1b09a9), ahead of S4's second round. Every pad behaviour is checked without a pad, by unit timelines and the
    harness under Wine (GraceUI's D205); what only a real pad shows waits for testers (S11.1.a). EldenNet's side is the
    opt-in only (S11.4.c; GraceUI's docs/eldennet-changes.md §47).
- ab The Hotkeys page lists every hotkey, live (GraceUI 0.2.15) [done]
  - refs: GraceUI:D115, GraceUI:D204, GraceUI:D206, WHY§361
  - gives: shipped in 0.2 instead of 0.6, at the owner's word, on 2026-11-22 (GraceUI feat/foundations f6fb731): the
    menu's key, then each mod's hotkeys with their names, keys, pad chords and states. The menu's key is shown locked,
    "Later version", until rebinding (S11.2.ac). EldenNet gives each hotkey a player's name (GraceUI's
    docs/eldennet-changes.md §48).
- ac Rebinding hotkeys on GraceUI's Hotkeys page, for every mod (GraceUI's proposal 0009) [done]
  - needs: ab
  - refs: G37, O94, O77, GraceUI:D115, GraceUI:D205, GraceUI:D208, GraceUI:D209, GraceUI:D210, GraceUI:D211, WHY§362, WHY§366
  - gives: put to the owner on 2026-11-22 and decided the same day, as Grace and Engine recommended: every binding on
    GraceUI › Hotkeys, a taken key asked about and then moved, pad chords by two pickers, ABI 1.4's describe_hotkey,
    and built now, in 0.2.x. EldenNet's side is S11.4.c. Built the same day as GraceUI 0.2.16 (protocol 1.4, ABI 1.4;
    feat/foundations bc211cc): Change key, Change pad chord, Reset, a taken key confirmed then moved, hotkeys.menu live,
    describe_hotkey and a changed event; the bindings in game only (O77's note; GraceUI's docs/eldennet-changes.md §49).
- ad A wait handle for each mod's events (GraceUI's D71, ABI 1.5) [done]
  - refs: NPC§5.1, WHY§364, GraceUI:D212, GraceUI:D71, WHY§373
  - gives: asked by EldenNet's first conversation on 2026-11-22, for T6's opening within 50 ms: a mod gives GraceUI a
    Win32 event, set whenever something is queued for it (a hotkey's press or change, a holder's event, a protocol
    event, the display event), never a callback. T6 waits on it, with its 100 ms as the fallback. Built the same day as
    GraceUI 0.2.17 (feat/foundations 77ffd2e; GraceUI's docs/eldennet-changes.md §50).
- ae Text and secret settings, forms, row secrets and search typed in game (GraceUI 0.2.18) [done]
  - refs: G38, GraceUI:D214, GraceUI:D57, WHY§378, WHY§380
  - gives: built on 2026-11-22 (GraceUI feat/foundations a170951) as S7.2.c's part a. EldenNet's fields that read "set
    in the browser view" in game can be typed in game too from 0.2.18 (PAGES §4.6.2's note; GraceUI's
    docs/eldennet-changes.md §52).
- af Topic families and a page's master list in both views (GraceUI 0.2.19, protocol 1.5) [done]
  - refs: G38, GraceUI:D215, GraceUI:D36, WHY§383, WHY§384
  - gives: built on 2026-11-22 (GraceUI feat/foundations fbd4ec3) as S7.2.c's part b; for Named NPCs, NPC types,
    Playthrough, History and the editor's lists (GraceUI's docs/eldennet-changes.md §53).
- ag Slow commands, answered within 90 s (GraceUI 0.2.20, protocol 1.6) [done]
  - refs: G38, GraceUI:D216, GraceUI:D169, WHY§386
  - gives: built on 2026-11-22 (GraceUI feat/foundations 4749729) as S7.2.c's part c; for `profile.draft` (GraceUI's
    docs/eldennet-changes.md §54).
- ah The editor block in both views (GraceUI 0.2.21, protocol 1.7) [done]
  - refs: G38, GraceUI:D217, WHY§391, WHY§392, WHY§377
  - gives: built on 2026-11-22 (GraceUI feat/foundations f35f495) as S7.2.c's part d; for the profile editor's Profile
    tab (S7.2.b; GraceUI's docs/eldennet-changes.md §55).
- ai A save's chosen row in both views (GraceUI 0.2.22) [done]
  - refs: GraceUI:D218, GraceUI:D215, WHY§393, WHY§387
  - gives: built on 2026-11-22 (GraceUI feat/foundations 62f492e) at EldenNet's request; for the profile editor
    (S7.2.b; GraceUI's docs/eldennet-changes.md §56).
- aj Search across spaces in game (GraceUI 0.2.23) [done]
  - refs: GraceUI:D219, GraceUI:D166, GraceUI:D214, WHY§465
  - gives: built on 2026-11-23 (GraceUI feat/foundations 8776e80 and b52cd7d), brought forward from GraceUI 0.4 at the
    owner's go-ahead: the menu's search in game finds every space's settings, each named by its space and opened on
    its home page with its row revealed, as the browser view's already did. No change of ABI or protocol, and nothing
    for EldenNet to change (GraceUI's docs/eldennet-changes.md §58).
- ak The init's step readable from outside, for a stalled start (GraceUI 0.2.24) [done]
  - refs: GraceUI:D220, GraceUI:D175, WHY§467, WHY§255
  - gives: built on 2026-11-23 (GraceUI feat/foundations 79c1c24): the init thread sets a step before each part,
    read through GraceUI_Test_InitStep in the test build and written by the spike observer as init_step;
    report.py names it when the host never hooked, and its movement row now says S10.1.m. No change of ABI or
    protocol (GraceUI's docs/eldennet-changes.md §59).
- al Other devices at home: the switch, Pair a device in game, Forget, and what a paired device may not do (GraceUI 0.2.25, protocol 1.8) [done]
  - refs: G9, GraceUI:D221, GraceUI:D222, GraceUI:D223, GraceUI:D224, GraceUI:D225, GraceUI:D66, GraceUI:D113, WHY§490, WHY§491, WHY§492
  - gives: built on 2026-11-23 (GraceUI feat/foundations b1eb5bc to bc8fb8f) at the owner's go-ahead. A server suite of
    9 cases on 127.0.0.2 and a pairing harness scenario through the real menu under Wine (13 checks; 245 in the full
    harness, the MinGW build whole and the clang-cl build all but the menu's frame-cost p99, which passed alone); an
    independent review found no way past the pairing page and five gaps, fixed before release (D225). The command's
    view (§7.3, D224) closes S11.2.q's open item. EldenNet marks its sensitive commands (S11.4.e; GraceUI's
    docs/eldennet-changes.md §60).
- am Uploads: a space's file commands, the drop zone, POST /upload with a one-use ticket, a mod's file through ABI 1.6 (GraceUI 0.2.26, protocol 1.9, ABI 1.6) [done]
  - refs: G28, GraceUI:D226, GraceUI:D227, GraceUI:D228, GraceUI:D229, GraceUI:D114, GraceUI:D103, WHY§512, WHY§513, WHY§514
  - gives: built on 2026-11-23 (GraceUI feat/foundations b1f98bd to 2754912) at the owner's go-ahead. A server suite of
    five upload cases (the ticket, its size and hash, one at a time, one file queued a space at a time, this PC alone)
    on Linux and under Wine; a browser test through the page's own drop zone; the pages harness scenario's upload
    through the real ABI under Wine (246 checks in the full harness, each build whole); an independent review found no
    way past the ticket and five gaps, fixed before release (D229). EldenNet declares plugins.install as a file command
    and reads its file through ABI 1.6 (S17.1.e; GraceUI's docs/eldennet-changes.md §61).
- an The first frames' step and GraceUI's log beside the spike report, for A1's crashes (GraceUI 0.2.27, test build) [done]
  - refs: GraceUI:D230, GraceUI:D220, GraceUI:D175, WHY§509, WHY§516
  - gives: built on 2026-11-23 (GraceUI feat/foundations 7022e43). Each state line carries frame_step (1 to 11, GraceUI's
    first frames from a Present through its detour to the game's Present returning after its first frame), with a line
    at each change; report.py names the step when nothing was drawn; graceui-log.txt beside the report holds GraceUI's
    own log, never in the report. Both spike scenarios check it (248 checks in the full harness). The next package's
    runs place A1's fall within GraceUI's first frames (GraceUI's docs/eldennet-changes.md §62).
- ao The spike observer's fault recorder (GraceUI 0.2.28, test-only) [done]
  - refs: GraceUI:D231, GraceUI:D230, WHY§518
  - gives: built on 2026-11-23 (GraceUI feat/foundations 6edaca4, run dffd92b). A vectored handler records, never handles,
    each fault's code, access, null target, frame step and the faulting thread's frames (the return address first where
    the pointer is 0), as fixed words in the report and module names in graceui-faults.txt; 250 checks in the full
    harness.
- ap The menu's pointer by the mouse's own motion (GraceUI 0.2.29), for the owner's rubber-band mouse in A5 [done]
  - refs: GraceUI:D232, GraceUI:D130, GraceUI:D176, WHY§519
  - gives: built on 2026-11-23 (GraceUI feat/foundations 6a25179). Raw input's or DirectInput's deltas move GraceUI's
    pointer while a holder has the mouse; a harness game that recentres its cursor checks it. Its full harness run
    passed the same day on both builds, 252 checks (GraceUI 142eb49). Next: 0.2.30 with the owner's G40 (Alt+Tab: the
    menu stays open) and G41 (Tab no longer moves between elements in game), which spikes.5 waits for.
- aq The menu across an Alt+Tab, and no Tab between elements in game (GraceUI 0.2.30) [done]
  - refs: G40, G41, GraceUI:D233, WHY§533
  - gives: built on 2026-11-23 (GraceUI feat/foundations 45998e9, run a04a234), with the observer's fault recorder
    taking 0xC0000374 too (d2f352d). The harness's menu-away scenario: Tab moves no focus; away and back through the
    real menu on the same page and row; danger while away closes it. 256 checks, both builds.
- ar A test build's free port and grace-dev's master detail (GraceUI 0.2.31) [done]
  - refs: GraceUI:D234, WHY§524, WHY§526, WHY§535
  - gives: built on 2026-11-23 (GraceUI feat/foundations 6a50f1d, 0d034ea and 386d1ba) at the owner's go-ahead:
    GRACEUI_TEST_PORT (free or a port) serves a test build's browser view off 8642 with the settings unchanged, and
    `--dump` gives a page's topics until none is new. 258 checks in GraceUI's full harness. EldenNet's side is
    S11.2.as.
- as EldenNet's GraceUI cases on a free port, and Named NPCs' goldens with a master's detail (GraceUI's docs/eldennet-changes.md §64) [done]
  - needs: ar
  - refs: GraceUI:D234, WHY§535, WHY§524, WHY§540, WHY§541, WHY§542
  - gives: the cases set GRACEUI_TEST_PORT=free and read the port from GraceUI_Test_GetServer; the editor's case stops
    writing a port into GraceUI's settings.json; the goldens regenerated with 0.2.31's grace-dev; graceui-sys's pin
    moved when the vendored files change. Done on 2026-11-23 (engine wip/s12-pin bad88ac and 0f537ed, merged at
    4bfccf9): graceui-sys at GraceUI 386d1ba (0.2.31, ABI 1.6, protocol 1.9; EldenNet uses neither's uploads; floor
    0.2.22), GRACE_ENV for the GraceUI cases, the editor's settings with no port, and only the two Named NPCs goldens
    changed, to the chosen row's detail. GCC 39 of 39 with the pages' lint and preview, eval 8 of 8; clang-cl's nine
    unit programs and 18 GraceUI and spike cases under Wine, every server on a free port.

- at GraceUI's test build guards its own heap, for spikes.6 (GraceUI 0.2.32) [done]
  - refs: GraceUI:D235, GraceUI:D231, WHY§536, WHY§539, WHY§546, WHY§547, WHY§548
  - gives: built on 2026-11-23 (GraceUI feat/foundations 093fd51, 7fe1248 and 511ec93) at Engine's request: guard bytes
    and a sealed header on every block of graceui.dll's own, a quarantine of freed blocks, checks at each free and
    every 5 s, a breach raised as 0xE0475548 and named in the spike report by its block and its maker (module and
    offset). The full harness (266 checks, its regression run with GRACEUI_TEST_HEAP_GUARD=off) and a sweep of every
    scenario with the guard on found no breach under Wine. spikes.6 ships graceui.pdb beside the test build's
    graceui.dll (GraceUI's docs/eldennet-changes.md §65), after spikes.5's results.

- au The owner's spikes.5 findings in GraceUI: the pointer kept where the mouse took it, still or moving; the observer's typing test on the keyboard and the pad only (GraceUI 0.2.33) [done]
  - refs: GraceUI:D236, GraceUI:D232, O113, WHY§549, WHY§559, WHY§560
  - gives: built on 2026-11-23 (GraceUI feat/foundations 910ad0a, run 2e219de). The menu-recentred scenario holds still
    for 1.5 s and keeps the pointer; the spike scenario's typing test checks the letters reach the panel and the mouse
    the game. For spikes.6, with 0.2.31's free test port and 0.2.32's heap guard.
- av G42: the menu's focus ring after a key or the pad, gone with the mouse (GraceUI 0.2.33) [done]
  - refs: G42, GraceUI:D237
  - gives: decided by the owner on 2026-11-23 as recommended ("After keys or pad") and built the same day (GraceUI
    feat/foundations 63d63c3); the harness's menu-focus-ring scenario reads the ring's pixels beside the focus (none at
    open, there after a key, gone after a mouse move, the focus kept). EldenNet's goldens do not change.
- aw The spike report places a dropped press: the game window's focus and place, the presses that reached the game, each input detour's longest call and the game's gaps between DirectInput reads, in each state line (GraceUI 0.2.34) [done]
  - refs: GraceUI:D238, GraceUI:D239, WHY§566, WHY§570
  - gives: built on 2026-11-24 (GraceUI feat/foundations d3a6837, 2d8cef8) at Engine's request after spikes.6's A1.
    The harness checks each count (a press with no holder by DirectInput and by message, focus lost and gained, a
    300 ms gap between reads, the detours' longest calls). The owner's A1 run again showed the first A1's drops a
    first-run effect (WHY§566); for a next one, the owner's rough time of a missed press is set against the state
    line near it. For spikes.7.
- ax S10.3.d's GraceUI side: where each hooked function leads, in GraceUI's test build, and a mod of EldenNet's kind beside a second copy each way round (GraceUI 0.2.35) [done]
  - refs: GraceUI:D240, GraceUI:D72, GraceUI:D102, WHY§581, WHY§582
  - gives: built on 2026-11-24 (GraceUI feat/foundations f368290) at Engine's request; GraceUI_Test_GetHookLead says,
    per hook, whether its entry leads to the active copy's detour and into which module. Left for S10.3.d: EldenNet's
    own case against GraceUI's test build (a second copy beside the game while EldenNet runs; every hook leading into
    the active copy).
- ay S11.4.c's italic face: EB Garamond Italic in GraceUI's fonts folder for mods' faces (GraceUI 0.2.36) [done]
  - refs: GraceUI:D241, GraceUI:D139
  - gives: built on 2026-11-24 (GraceUI feat/foundations 9f536a0); EldenNet registers it as a third scaled face for
    the Tarnished's lines. Rounded corners need no change in GraceUI (GraceUI's docs/eldennet-changes.md §69).
- az The in-game menu's pad mode: the key hints as the pad's buttons, Y for search, View for the hints, the right stick to scroll; a pad-only walkthrough in the harness (GraceUI 0.2.37) [done]
  - refs: GraceUI:D242, GraceUI:D33, GraceUI:D237
  - gives: built on 2026-11-24 (GraceUI feat/foundations a9755cb); the menu-pad scenario is the first of v1.0's
    pad-only walkthrough. Left for later: §3.8's key caps for the keyboard (they would move every golden), a 44 px
    floor for smaller rows, and Start's quick switches. Nothing for EldenNet to change (GraceUI's
    docs/eldennet-changes.md §70).
- ba What pressed a hotkey (ABI 1.7) and the notice when GraceUI's own copy idles (GraceUI 0.2.38) [done]
  - refs: GraceUI:D243, GraceUI:D244, GraceUI:D240, WHY§585
  - gives: built on 2026-11-24 (GraceUI feat/foundations 3ea17b6) at Engine's request after its second-copy and chord
    cases; EldenNet reads hotkey_by for the chat box's via and its swallow, with its pin moving to 0.2.38. Pinned the
    same day (engine 678b313, merged at 6930988; WHY§585, §590).
- bb The preview's three findings in GraceUI's menu: the links back by the space's increment, the rail's ring whole, a related row's words clear of its ring (GraceUI 0.2.39) [done]
  - refs: GraceUI:D245, GraceUI:D173, WHY§595, WHY§599
  - gives: built on 2026-11-24 (GraceUI feat/foundations c9d699e) from Engine's preview shots (S11.4.c); EldenNet
    regenerates its goldens with a Related card at 0.2.39, with its next pin. Pinned the same day with Content packs
    (engine 7773f47, merged at 86d3991): every golden moved by its Related rows alone (WHY§599); the faces by name
    (GRACEUI_FACES_ELDENNET, D139).
- bc The menu's keyboard hints as key caps (GraceUI 0.2.40) [done]
  - refs: GraceUI:D246, GraceUI:D242, WHY§606, WHY§607
  - gives: built on 2026-11-24 (GraceUI feat/foundations c53f414; GraceUI's docs/eldennet-changes.md §73): each key of
    the footer's hints in a cap, its label beside it, so every golden's footer moves. EldenNet pins 0.2.40 once
    GraceUI's full run is green, regenerates its goldens once, and reads a whole hints line from
    GraceUiTestMenu.footer instead of the screen. Pinned the same day (engine b294e06, merged at 01ed439): all 18
    goldens moved by their footer alone (WHY§606); no check of the fake game's harness read a whole hints line, so
    none changed (WHY§607).
- bd The key caps' arrows drawn (GraceUI 0.2.41) [done]
  - refs: GraceUI:D247, GraceUI:D246
  - gives: built on 2026-11-24 (GraceUI feat/foundations 94284d7, with the gap after "Shift+" and its run in 0ed0e61):
    each arrow in a footer's key cap drawn as a shaft and a head, centred, instead of the mono face's glyph.
    EldenNet's footers with arrows move at its next pin after S11.2.bc, which takes 0.2.41 and 0.2.42 (S11.2.be)
    together; GraceUiTestMenu.footer is unchanged. Pinned with 0.2.42 to 0.2.44 (engine c9832bb, merged at 0538221;
    WHY§617).
- be The rail's foot for a mod's categories, and empty words without "yet" (GraceUI 0.2.42, protocol 1.10) [done]
  - refs: GraceUI:D248, GraceUI:D249, PAGES§4.2.1, PAGES§4.6.9, O119
  - gives: asked by Engine from Content packs on 2026-11-24; Grace builds both as framework details of the design
    decided (its D248 and D249): a category may say "foot": true, and both views pin such categories to the rail's
    bottom under a rule; a block with no items and no words of its own reads "Nothing to show." in both views (no
    "yet", which SP5 and GraceUI's invariant 2 both forbid for anything not reached). EldenNet then marks Settings,
    Content packs and Docs as its foot. Built the same day (GraceUI feat/foundations 9157984, its run in b36bd2a);
    foot categories come after every other. EldenNet takes 0.2.41 and 0.2.42 in one pin after S11.2.bc. Pinned at
    0.2.44 (engine c9832bb, merged at 0538221): Settings, Docs and Content packs are EldenNet's foot.
- bf A table's own filter bar and sort, done in the view (GraceUI's proposal 0012, G43 (a); protocol 1.11) [done]
  - refs: G43, GraceUI:D250, PAGES§4.6.2
  - gives: put to the owner on 2026-11-24 and decided as recommended (G43 (a), the owner's words "(a) Filter bar now,
    Events later (Recommended)"): a table or a master list carries `filter_bar`, up to four filters from the values
    its published rows hold, up to four sort options on a column or a hidden key of each row, an optional search on
    named columns, all in the view and never sent to the space; a row with no value for the key sorts last either
    way (GraceUI feat/foundations 1d6a41c). For AI › Requests (0.2), Named NPCs and Memories
    (0.3); Events' paged filtering is designed with its pages for 0.4. Engine answered the proposal's §6 that day
    (`calls` and the roster are whole state topics); the hidden keys are last_met_s, first_met_s, at_ms,
    first_token_ms, total_ms, tokens, a memory's time and weight; "names as shown" is the search over the name column.
    Built the same day as GraceUI 0.2.43 (D250, feat/foundations 72f77a0, its run there; GraceUI's
    docs/eldennet-changes.md §76). EldenNet's next pin takes 0.2.41 to 0.2.43 together, and AI › Requests uses it.
- bg A document block, a prose form field and the report preview (GraceUI's proposal 0013, G44 (a)) [done]
  - refs: G44, GraceUI:D251, PAGES§4.6.8, PAGES§4.6.9, G16
  - gives: GraceUI's answer to Docs and Tools › Bug report (2026-11-24): a document block on a master page (headings,
    paragraphs, lists, code, tables, spans with links to other documents, never a URL); `"prose": true` on a form
    field (2000 characters); the report preview drawn at last (parts with their fields, an optional part's switch
    sending the space's own command). Engine asked the same day for a link to a heading, a note block, code blocks up
    to 16 KiB and a multi-line field in the preview, all four taken into GraceUI's proposal 0013. Put to the owner the
    same day and decided as recommended (G44 (a), "(a) All three (Recommended)"): the three together, in the protocol
    minor after the filter bar's. Until then the bug report's preview is built from a table with a switch column and
    a key-value list per part; Docs' documents are drafted in our own words for the owner's review meanwhile.
    Built the same day as GraceUI 0.2.44 (D251, protocol 1.12, feat/foundations 3fac29b; GraceUI's
    docs/eldennet-changes.md §77), in both views, the demo's Handbook, lamp report and Notes field as examples: Docs a
    master page whose list's own filter-bar search covers titles and headings only; "What happened" a form field with
    `"prose": true`; `report_preview` sending the space's command for a part's switch. EldenNet's Docs and Bug report
    drop their stand-ins with its next pin, which takes 0.2.41 to 0.2.44 together. Done the same day (engine
    0538221; S11.4.a).
- bh Quick switches and live updates, then a space's scope and paged tables (GraceUI's proposal 0014, G45 (a)) [done]
  - refs: G45, GraceUI:D252, GraceUI:D254, GraceUI:D255, PAGES§4.6.1, PAGES§4.6.4, PAGES§4.9
  - gives: decided by the owner on 2026-11-24 (G45 (a), "All four, in two steps (Recommended)"): quick switches (a
    setting's shortcut or a session switch with its state) and live updates (Live, every 5 s, Paused) first, as
    protocol 1.13, for EldenNet 0.2's Home, Requests and Pause AI; then a space's scope (the Journey) and paged tables,
    as the next minor, for 0.3's Journey, Conversations and later Events. Engine's answers the same day: a topic of its
    own, `journeys`, since its labels carry the character's name (PV); a family member per journey for Playthrough and
    Memories; 200 rows a page and a total of perceived events only (SP7); Pause AI as `ai.pause` with {"on"}, its state
    `status.ai_paused`; Named NPCs scoped, its list a family per journey, Nearby only on the current journey.
    Step one built the same day as GraceUI 0.2.45 (D252, protocol 1.13, feat/foundations 385d80e; GraceUI's
    docs/eldennet-changes.md §78): quick switches (a setting's shortcut, or a session switch reading a boolean field
    of a state topic; pad Start opens them in game, the power button in the browser) and live updates (Live, every
    5 s, Paused; Paused keeps watching and counts what came). EldenNet's Pause AI binds as `ai.pause` with
    `status.ai_paused`. Step two (the scope and paged tables, protocol 1.14) takes Engine's answers.
    GraceUI 0.2.46 the same day (D253, feat/foundations fe7d9db, its run in b83ec41): fixes from EldenNet's 0.2.44 pin,
    a document's member watched in game, so Docs shows, and a preview's fields wrapped with their line breaks kept.
    Step two the same day as GraceUI 0.2.47 (D254, protocol 1.14, feat/foundations 7e076dd; GraceUI's
    docs/eldennet-changes.md §80), in the formats Engine gave: the Journey as a space's scope on its own `journeys`
    topic, scoped pages reading a family member per journey, a read-only journey greying the page, and tables and
    master lists read a page at a time (filters, sort, search and scope sent; Show more; New rows). For EldenNet 0.3's
    History, Playthrough and Named NPCs.
    GraceUI 0.2.48 (D255, feat/foundations b9eb970): four fixes to D254's paging found by a review of 0.2.47; EldenNet's
    0.3 pin takes 0.2.48, and publishes its History pages' changes topic when a character loads.
- bi What is out of view costs nothing, pages open at their top, a row drawer and a header switch (GraceUI 0.2.49, protocol 1.15) [done]
  - refs: GraceUI:D256, GraceUI:D253, WHY§633, WHY§635, WHY§636, WHY§637
  - gives: built on 2026-11-24 (GraceUI feat/foundations b5b7204; GraceUI's docs/eldennet-changes.md §82) from
    EldenNet's 0.2.46 pin: the tessellator skips what lies wholly outside its clip, so Docs stays within a mod's draw
    limits; a page opens on its first stop with its header in view; a table's body column may be `"drawer": true`, in
    a row's drawer; a page's header action may be a switch on a state topic's boolean. EldenNet's next pin (after
    S11.4.a's System pages) takes 0.2.49: Docs' exit dropped, Requests' Why and Text shown in the drawer, Home's Pause AI
    chip beside the quick switch.
    Taken by EldenNet's pin of 2026-11-25 at 0.2.53 (engine 6b92444; WHY§646, §647, §650).
- bj Live feeds and log tails drawn in game, and a filter bar on a stream (GraceUI 0.2.50, protocol 1.16) [done]
  - refs: GraceUI:D257, PAGES§4.6.7
  - gives: built on 2026-11-24 (GraceUI feat/foundations 789a17f; GraceUI's docs/eldennet-changes.md §83): in game a
    stream shows its newest 200 rows, each with its time, wrapped (System › Logs and any feed on Home); a log tail may
    carry a filter bar (a `level` filter and a search on the line), standing in for PAGES §4.6.7's level tiles as one
    control in both views. EldenNet's next pin takes it with 0.2.49, a `level` on each log row.
    Taken by EldenNet's pin of 2026-11-25 at 0.2.53 (engine 6b92444; WHY§646, §651): EldenNet's GraceUI floor is 0.2.50,
    the first whose page check takes a filter bar on a stream.
- bk A page in the browser alone, shown with a setting, behind a gate, with a ribbon (GraceUI 0.2.51, protocol 1.17) [done]
  - refs: GraceUI:D258, PAGES§4.6.8, PAGES§4.9
  - gives: built on 2026-11-24 (GraceUI feat/foundations 337b143; GraceUI's docs/eldennet-changes.md §84) for
    EldenNet's Tools › Workshop (D10, SP8): `browser_only`, `shown_with = "debug.panel"`, a `gate` with the space's own
    words once a browser session, and a `ribbon` at the page's top while it is open. SP8's ribbon is read as each
    page's: every page that shows unfiltered developer content carries it (Workshop now, the Event monitor's plumbing at
    0.4), not every page of the session. For Workshop's build after the next pin.
    Taken by Workshop's build on 2026-11-27 (engine d1a96c2).
- bl A panel drawn in each frame by its mod's callback, on the present thread: on_present, told its time and whether the menu is open (GraceUI 0.2.52, ABI 1.8) [done]
  - refs: GraceUI:D259, GraceUI:D71, WHY§364, WHY§645, PAGES§4.6.7
  - gives: built on 2026-11-25 (GraceUI feat/foundations 832b8d9; GraceUI's docs/eldennet-changes.md §85): one of a
    mod's panels gets a callback on the present thread with room reserved for its lists; it answers KEEP or DRAW, and
    GraceUI copies and checks the list without allocating. Each call is told the frame, its delta, the panel's place,
    `spent_us` (the mod's callbacks together in the frame before) and GRACEUI_PRESENT_MENU_OPEN. Over 0.5 ms a frame for
    120 frames, or an exception, suspends a mod's callbacks for the session. For EldenNet's subtitle fades and world
    labels at the frame rate, and Performance's frame cost from `spent_us` by the flag, when taken. Nothing changes for
    EldenNet until it opts in.
- bm The in-game points from EldenNet's 0.2.46 build: a table's column labels and slots, wrapped sentences and descriptions, a tile's unit in the small face (GraceUI 0.2.53) [done]
  - refs: GraceUI:D260, WHY§642, WHY§643, PAGES§4.6.7
  - gives: built on 2026-11-25 (GraceUI main 7fa3042; GraceUI's docs/eldennet-changes.md §86). In grace-view alone, with no change to EldenNet's page data: the in-game table gets a header line and a slot
    per column (numbers right-aligned; a missing cell leaves its slot empty), or each value with its column's label when
    slots would be too narrow; a computed sentence and a section's description wrap to the card; a tile's unit drawn in
    the small face. Taken with 0.2.49 to 0.2.52 by EldenNet's pin of 2026-11-25 (engine 6b92444; WHY§652).
- bn Wrapped in game: a page's description, a statement, a key-value list's value and a focused setting's help (GraceUI 0.2.54) [done]
  - refs: GraceUI:D260, WHY§642, PAGES§4.6
  - gives: GraceUI's D261, built on 2026-11-25 (GraceUI feat/foundations 806d5dd; GraceUI's docs/eldennet-changes.md
    §87); in grace-view alone, with no change to EldenNet's page data, the protocol or the ABI. EldenNet's goldens move
    with it at the next pin.
- bo The points from EldenNet's 0.2.53 pin: a stream's rows in grace-dev's dump, words for an unpaged filter's values, no drawer for an empty row, a stream's bar with or without rows, a page's first focus in its body, slots by their widest values (GraceUI 0.2.55, protocol 1.18) [done]
  - refs: GraceUI:D260, WHY§648, WHY§649, WHY§650, WHY§651, WHY§652, PAGES§4.6.7
  - gives: GraceUI's D262, agreed and built on 2026-11-25 (GraceUI feat/foundations 3623304; GraceUI's
    docs/eldennet-changes.md §88). An unpaged filter's `choices` (protocol 1.18) raises EldenNet's floor
    to 0.2.55 once Logs' Level filter takes words of its own, which go to the owner first. Home's first focus leaves the
    Pause AI switch, so a stray Enter after F5 pauses nothing (amending D256); a cut cell ends in "…". With no body
    control yet, the first focus is the first section's label. EldenNet's next pin takes 0.2.54 and 0.2.55.
- bp The Bug report's copy and save through GraceUI's share (GraceUI's proposal 0015; GraceUI 0.2.56, protocol 1.19) [done]
  - refs: GraceUI:docs/proposals/0015-report-copy-and-save.md, WHY§653, PAGES§4.6.8
  - gives: GraceUI's D263, settled on 2026-11-25 in EldenNet's formats (WHY§653): the scanned report as the preview's
    `share`, the clipboard GraceUI's in both views, `report.save` EldenNet's in game and a download in the browser,
    neither text nor buttons on a paired device. For EldenNet's 0.6 Bug report, or sooner.
    Built the same day (GraceUI feat/foundations e62f0ca; GraceUI's docs/eldennet-changes.md §89): `share = { copy =
    true, save = "report.save" }` on the preview block, `report.save` sensitive and not a file command, the block's topic
    the space's own; a device receives no `share` for any topic a report preview draws. EldenNet's floor for it is
    0.2.56. Copy alone also serves Workshop's unknown characters' TOML.
    EldenNet's side is built since 2026-12-23 (engine 2d69cc0e; WHY§1651), ahead of 0.6: what is shared, the look over
    it, and the file in game.
- bq This-PC-only pages and topics, and page data above GraceUI's minor refused at registration (GraceUI 0.2.57, protocol 1.20) [done]
  - refs: GraceUI:D258, WHY§653, PAGES§4.6.8, O132
  - gives: GraceUI's D264, agreed on 2026-11-25 from EldenNet's Workshop survey: a page's `pc_only` keeps it out of a
    paired device's view and page data, a topic's `pc_only` refuses a device's watch ("Only on the PC the game runs
    on."), checked so that such a topic is drawn on such pages alone and a setting homed there is sensitive; and
    register_pages refuses page data whose minor its GraceUI does not have, in its log and its one notice. Workshop
    takes both marks at the pin after it (O132: not released before).
    Built the same day (GraceUI feat/foundations b4e10f8; GraceUI's docs/eldennet-changes.md §90): commands named only
    on pc_only pages are sensitive, and settings homed there are left out of a device's settings topic; page data's
    minor is the floor's (20 with pc_only).
- br A space check of the browser view over a consumer's space folder (GraceUI 0.2.58) [done]
  - refs: GraceUI:D258, PAGES§4.6.8
  - gives: GraceUI's D265, planned on 2026-11-25: `npm run check:space` runs the real browser view over GraceUI's fake
    host with a space's fixtures and prints a text dump per page and state (shown_with on and off, a gate before and
    after its confirm), with the contrast, CSP and console checks; EldenNet keeps the dump as a golden of its own.
    Built the same day (GraceUI feat/foundations 0c8d0fa; GraceUI's docs/eldennet-changes.md §91): the npm script
    `check:space` in GraceUI's web, over a space folder and a golden, dumping this PC's view, a paired device's and each
    shown_with switch turned the other way, a gated page's gate first and a page not there named absent.
- bs A slider's typed entry in both views: Enter or a press on the value, the bounds in words, snapped to the step (GraceUI 0.2.59) [done]
  - refs: GraceUI:D173, GraceUI:DESIGN§3.8, PAGES§4.5
  - gives: GraceUI's D266, built on 2026-11-27 (GraceUI feat/foundations 960d428; GraceUI's docs/eldennet-changes.md
    §92): every integer, number and duration setting may be typed (a full stop or comma for the decimal point, the unit
    ignored, snapped to the step within the bounds; a refusal in words under the row), with no change to the protocol,
    the page data or the ABI. EldenNet's settings hold no numbers yet; a dump with a slider focused gains "Enter  Type".
    Taken at EldenNet's pin of GraceUI 0.2.62 on 2026-11-27 (engine b37e90b), with no golden changed.
- bt Plain text in game: the menu's serif and display roles in Noto Sans when GraceUI's Plain text is on (GraceUI 0.2.60) [done]
  - refs: GraceUI:D180, PAGES§4.6
  - gives: GraceUI's D267, built on 2026-11-27 (GraceUI feat/foundations 111119f; GraceUI's docs/eldennet-changes.md
    §93): every space's pages in game follow GraceUI › Menu's Plain text, baked at launch and applied at once from the
    nearest sans bakes in a session; grace-dev's dumps keep the serif faces. EldenNet's own panels (subtitles, chat box,
    F11) keep their faces until GraceUI publishes the setting to mods and the owner decides they follow it (O134).
    Decided on 2026-11-27 (O134): the subtitles and the chat box follow it from the next launch, in Noto Sans of their
    own; for EldenNet's pin of GraceUI 0.2.61 (D268, ABI 1.9), which publishes the value to mods.
    Taken at EldenNet's pin of GraceUI 0.2.62 on 2026-11-27 (engine b37e90b), with grace-dev's serif dumps unchanged.
- bu Plain text for mods: plain_text at connect and with the display event, a mod's own Noto Sans faces from GraceUI's fonts folder (GraceUI 0.2.61, ABI 1.9) [done]
  - refs: GraceUI:D180, GraceUI:D241, O134
  - gives: GraceUI's D268, built on 2026-11-27 (GraceUI feat/foundations bdc260b; GraceUI's docs/eldennet-changes.md
    §94): `plain_text` (1 or 0) in GraceUiConnectAnswer (56 bytes) and in GRACEUI_EVENT_DISPLAY (168 bytes), set with
    ui.scale and its default at once, after warm-up and on each change; has_cap("plain-text") for older hosts; the
    faces registered from GraceUI's fonts folder in a mod's registration window. For O134's build at the next pin.
    Taken at EldenNet's pin of GraceUI 0.2.62 on 2026-11-27 (engine b37e90b; S11.4.g; WHY§681 to §683).
- bv The Workshop build's five points: the space check whole through a pipe and waiting for every topic, a page's presence in game by id, device search and shown_with pinned by tests (GraceUI 0.2.62) [done]
  - refs: GraceUI:D265, WHY§663, WHY§668
  - gives: GraceUI's D269, built on 2026-11-27 (GraceUI feat/foundations fc2205a; GraceUI's docs/eldennet-changes.md
    §95): the space check exits once its output is handed on and waits for every topic before its stillness, so
    EldenNet's browser golden can hold Home's and AI's text again; `GraceUI_Test_MenuPage(space, page)` answers a
    page's presence in game by id; a device's search and a shown_with page before the settings come are pinned by
    GraceUI's DOM tests. No change to the protocol, the page data or the ABI.
    Taken at EldenNet's pin of GraceUI 0.2.62 on 2026-11-27 (engine b37e90b; WHY§684, WHY§685): the browser golden
    from stdout with Home's and AI's text, and Workshop's absence in game by GraceUI_Test_MenuPage.
- bw A held d-pad or stick repeats in the menu, and in both views a repeat only moves along or steps a number (GraceUI 0.2.63) [done]
  - refs: GraceUI:D269, PAGES§4.6
  - gives: GraceUI's D270, built on 2026-11-27 (GraceUI main 01d6e94; GraceUI's docs/eldennet-changes.md §96): the
    first repeat after 400 ms, then every 80 ms; a repeat never turns a switch, follows a link or acts; a held Enter
    no longer closes the field it opened. Nothing for EldenNet to change; its own panels still time their own repeats.
- bx The in-game menu fades in on open and out on the player's close (GraceUI 0.2.64) [done]
  - refs: GraceUI:D271, PAGES§4.6
  - gives: GraceUI's D271, built on 2026-11-27 (GraceUI main 892d9f0; GraceUI's docs/eldennet-changes.md §97): 120 ms
    in, and 200 ms out on F5, Esc, B at the top level or the close button, input back with the game at once. Danger,
    a load, focus lost, the watchdog, a fault and the player's exit still take it away at once, cutting a fade short;
    Reduce motion turns both fades off. EldenNet's panels and notices draw as before. Nothing for EldenNet to change;
    a fake-game check that reads pixels just after a close waits about 250 ms first, or turns Reduce motion on.
- by In game a page's body fades in at a change of page (GraceUI 0.2.65) [done]
  - refs: GraceUI:D272, PAGES§4.6
  - gives: GraceUI's D272, built on 2026-11-27 (GraceUI main 006241c; GraceUI's docs/eldennet-changes.md §98): at a
    change of page or space (the rail, LT and RT, Page Up and Down, a link, the switcher) the new page's body fades in
    over 120 ms, its focus ring with it; the rail, the top bar and the key hints stay still; Reduce motion turns it
    off, and an open's own fade covers its first page. Nothing for EldenNet to change; a fake-game check that reads a
    page's pixels just after a change waits about 150 ms, or until the test build's alpha_milli reads 1000.
- bz GraceUI follows its own settings with the menu closed too; the test build's plain_text is right before the first open (GraceUI 0.2.66) [done]
  - refs: GraceUI:D273, WHY§686
  - gives: GraceUI's D273, built on 2026-11-27 (GraceUI main 68d68ea; GraceUI's docs/eldennet-changes.md §99), from
    the question of EldenNet's 0.2.62 pin (WHY§686): GraceUI's thread reads its own settings (Menu size, the theme,
    Plain text, Reduce motion) at its first wake and at every change, open or not, so GraceUI_Test_GetMenu's
    plain_text reads 1 before the menu first opens and follows a browser's change at once. Nothing a mod hears
    changes; EldenNet's Plain text case may read the field again at the next pin.
- ca An action's confirmation that waits, for Forget, and private topics as a lint guard (GraceUI 0.2.67, protocol 1.21) [done]
  - refs: GraceUI:D274, PAGES§4.6.5, WHY§690
  - gives: GraceUI's D274, built on 2026-11-27 (GraceUI main; GraceUI's docs/eldennet-changes.md §100), as EldenNet
    asked (WHY§690): `confirm_after_ms` (1 to 3000) on an action that asks first, its second press counting only after
    the wait, greyed until then in both views, so Forget declares 1000; and `private = true` on a topic, which the lint
    keeps out of any status, header switch, filter or setting choices, scope or quick switch. Page data using either
    names minor 21. For v0.3's pages (S12.2.a), at the pin that takes it.
- cb Steam's floating keyboard for the in-game menu's text fields on a pad (GraceUI 0.2.68) [done]
  - refs: GraceUI:D275
  - gives: GraceUI's D275, built on 2026-11-28 (GraceUI main; GraceUI's docs/eldennet-changes.md §101): an edit begun
    from a pad's press opens Steam's floating keyboard, one line beside the field, through the flat exports of the
    steam_api64.dll the game has loaded (never loading it, no SDK file, no game code); it closes when the field is let
    go or the menu closes. Nothing for EldenNet to change. GraceUI's log says once whether it opened; whether it shows
    over the game, reaches the field and keeps the window's focus is for S4's pad rows on testers' Decks or in Big
    Picture (the owner tests with keyboard and mouse). GraceUI offers an ABI slot for EldenNet's chat box to open it
    through GraceUI rather than call Steam itself; accepted for a later minor.
- cc Steam's floating keyboard for EldenNet's chat box, through GraceUI (GraceUI 0.2.69, ABI 1.10) [done]
  - refs: GraceUI:D276, DESIGN§2.6, NPC§5.6
  - gives: GraceUI's D276, built on 2026-11-28 (GraceUI main 0f0f5da; GraceUI's docs/eldennet-changes.md §102), the
    slot S11.2.cb offered: `pad_keyboard(consumer, &keyboard)` opens the keyboard beside a field of the caller's own
    panel while its holder asks for the keyboard; GRACEUI_UNAVAILABLE (12, new) off a Deck or Big Picture; GraceUI
    closes it whenever the holder ends. EldenNet's chat box opens it this way and makes no Steam call of its own, so
    DESIGN R2's one third-party call goes, at the pin that takes 0.2.69 and the build of the chat box's keyboard.
    In-game check with Deck testers, as 0.2.68's.
    Pinned on 2026-11-28 with 0.2.70 (engine eceed40, merged at 2411339; WHY§712); unused until the chat box's
    keyboard is built for S4. Used since 2026-12-24 (engine 59b1c438, S15.1.a).
- cd A line icon per rail category, from GraceUI's own set (GraceUI 0.2.70, protocol 1.22) [done]
  - refs: GraceUI:D277, O149
  - gives: GraceUI's D277, built on 2026-11-28 (GraceUI main 5702fae; GraceUI's docs/eldennet-changes.md §103): a
    category may name an icon from GraceUI's tokens/icons.toml, drawn before its name in both views and alone in the
    browser's collapsed rail; all of a space's categories or none, page data minor 22. Optional for EldenNet; Grace
    suggests an icon for each of the ten. It changes what players see, so it is put to the owner with v0.3's words
    and taken at the pin after the answer. The owner chose Grace's ten (O149), for the pin of 0.2.70.
    Taken on 2026-11-28 in v0.3's fourth slice (engine 176cdc1, merged at 2411339; WHY§712), with the floor at 0.2.70
    and page data minor 22.
- ce First light as a flow page, and check:space at an increment (GraceUI 0.2.71, protocol 1.23) [done]
  - refs: GraceUI:D278, PAGES§4.6.10, WHY§705
  - gives: GraceUI's D278, built on 2026-11-28 (GraceUI main 6406c36; GraceUI's docs/eldennet-changes.md §104): a page
    with `flow` is a setup flow outside the rail, drawn in both views, its tabs its steps, its state topic and step
    command EldenNet's, `start` landing the next menu opening and the dashboard's first load on it once a session, and an
    action's `opens` for Run setup again (PAGES §4.6.10's dated note). Page data minor 23. And WHY§705's point:
    `check:space --increment 0.3` welcomes EldenNet's space at its own increment, so the browser check's 0.2 stand-in
    goes at the next pin. For EldenNet's First light when it is built.
    Taken on 2026-11-28 with the pin of 0.2.75 (engine efc3c05, merged at 2fec0cb; WHY§727): the 0.2 stand-in is gone;
    no flow is used until First light is built.
- cf Talk key paused while a game menu is open (GraceUI 0.2.72, ABI 1.11) [done]
  - refs: GraceUI:D280, WHY§706, O152
  - gives: GraceUI's D280, built on 2026-11-28 (GraceUI main 322dffa; GraceUI's docs/eldennet-changes.md §105), as
    EldenNet asked (WHY§706): `set_hotkey_enabled` on menu open and close, after each connect; a press under way
    stays whole. A paused hotkey neither fires nor keeps its key from the game, so V reaches the game's menus as
    typed; GraceUI reads no menu state, so EldenNet pins it once the layout confirms one (Lodestar's menu_open scan
    in the twenty-second round). The Modifier drop-down (D279) stays postponed on its own branch (O150).
    Pinned with 0.2.75 (engine efc3c05; WHY§727), unused until the menu state is confirmed.
    Used since 2026-12-25 (engine 87110fc1; WHY§1816), after the owner's B would not go into a new character's name: the
    talk and skip keys are EldenNet's only in a world with the HUD up, and the game's everywhere else.
- cg The controls notice names the menu's own key (GraceUI 0.2.73) [done]
  - refs: GraceUI:D281
  - gives: GraceUI's D281, built on 2026-11-28 (GraceUI main dc81f03): the notice at the menu key's first press while
    a mod holds input names the key the player chose, as the Hotkeys page shows it, not F5 always. EldenNet's chat
    box, as a holder, gains it at the next pin; nothing to change. GraceUI's modders' guide is complete the same day.
    Taken with the pin of 0.2.75 (WHY§727).
- ch GraceUI's scrubbed log in a file (GraceUI 0.2.74) [done]
  - refs: GraceUI:D282, GraceUI:D84
  - gives: GraceUI's D282, built on 2026-11-28 (GraceUI main 2b57391): GraceUI's own lines, as the debugger gets them,
    in `user\graceui.log` (this session's) and `graceui-previous.log` (the one before), at most 1 MiB a session, a
    line that seems to name a place on the PC left out (PV3), and no session's log lost when the previous file is held
    open. Mods' ids only, never their text. EldenNet's crash watcher (O71) and Bug report may point players at the two
    files for GraceUI's part, at the next pin.
    Taken with the pin of 0.2.75 (WHY§727); naming the files on EldenNet's pages waits for the owner's words.
    The owner's words on 2026-11-29 (O154): troubleshooting and Bug report name both files; built in the next slice.
    Built on 2026-11-29 in v0.3's sixth slice (engine b91bcdf; WHY§731): step 4 and a section of Bug report's own.
- ci Any mod's space compiled by GraceUI's page tool, and a fourth example mod (GraceUI 0.2.75) [done]
  - refs: GraceUI:D283
  - gives: GraceUI's D283, built on 2026-11-28 (GraceUI main b51b5e6): `tools/pages/build.py --build` compiles a mod's
    space after the page lint (pages.json, settings.json, a C header if asked), and `examples/hello-space` is built
    that way. No change to the protocol or the ABI. EldenNet's own page build keeps working; it may call the pinned
    GraceUI's tool at its own minor when that suits. Taken with the pin of 0.2.75 (v0.3's fifth slice).
- cj A C mock of GraceUI's ABI for a mod's own tests (GraceUI main, no version) [done]
  - refs: GraceUI:D285
  - gives: GraceUI's D285, on main 2026-11-28: `src/graceui-mock/`, a pure C99 table of ABI 1 that answers as GraceUI
    does, records every call and hands poll the events a test queues; it can be cut to an older minor or put in the
    notice-only mode. Optional for EldenNet: its Linux tests could take their table from it where the DLL takes its
    table from one place.
    At the pin of 0.2.80 (WHY§730) not vendored: EldenNet's own fake GraceUI already answers as 0.2.76 does.
- ck Publishing before a space is registered answers not yet (GraceUI 0.2.76) [done]
  - refs: GraceUI:D286
  - gives: GraceUI's D286, on main 2026-11-28 (GraceUI's docs/eldennet-changes.md §108): `publish` from a mod that has
    not registered its space answers GRACEUI_NOT_YET, as graceui.h always said, not GRACEUI_REFUSED. Nothing to do if
    eldennet.dll registers before it publishes; checked at the pin after 0.2.75's.
    Checked at the pin of 0.2.80 (WHY§730): it registers straight after connecting and publishes only once that
    answered OK, and it never reconnects within a session.
- cl An accessibility audit of the browser view (GraceUI 0.2.77) [done]
  - refs: GraceUI:D287
  - gives: GraceUI's D287, on main 2026-11-28 (430699e; GraceUI's docs/eldennet-changes.md §109): check:space also
    audits names, roles and their states, references, landmarks, headings and 32 px targets at the default Menu size,
    in both themes; switches, sliders and some links on EldenNet's pages grow to 32 px in the browser. The dump's text
    is unchanged. At the pin that takes it, EldenNet runs the check on its space: a finding in page data is EldenNet's
    to fix (a heading's level, for one), one in GraceUI's drawing goes to Grace. The in-game half follows.
    Run at the pin of 0.2.80 (WHY§730) on both folders, before and after O154's section: no finding, nothing for Grace.
- cm The in-game menu's 32 px targets, and taller rows in pad mode (GraceUI 0.2.78) [done]
  - refs: GraceUI:D288
  - gives: GraceUI's D288, on main 2026-11-28 (29510b8; GraceUI's docs/eldennet-changes.md §110): each control's
    hit area grows to 32 x 32 px without moving what is drawn, and in pad mode the rail's rows and search's results
    are 44 px tall until a key or the mouse is used. Nothing for EldenNet to change; keyboard-mode goldens stay, a
    pad-mode one would take the taller rows.
    Taken with the pin of 0.2.80 (WHY§730): no golden moved.
- cn The Menu size set for a Steam Deck on the first run (GraceUI 0.2.79) [done]
  - refs: GraceUI:D289
  - gives: GraceUI's D289, on main 2026-11-28 (51b32ab; GraceUI's docs/eldennet-changes.md §111), building G6: on a
    first run with no settings yet, GraceUI asks Steam whether it runs on a Deck and, if so, sets the Menu size to 1.35
    through its own setting, sent to mods in the display event. Nothing changes once the player chose a size. For
    EldenNet: First light shows the scale and lets the player change it (G6), when First light is built; the
    subtitles already follow the Menu size through the display event, and may see 1.25 and then 1.35 on a Deck's first
    run.
    Taken with the pin of 0.2.80 (WHY§730); First light's scale step waits for First light.
- co Compact table rows, a setting of GraceUI's (GraceUI 0.2.80) [done]
  - refs: GraceUI:D290
  - gives: GraceUI's D290, on main 2026-11-28 (4ebdb8f; GraceUI's docs/eldennet-changes.md §112): GraceUI › Menu's Table
    rows, Comfortable (the default) or Compact, which draws every space's table rows 36 px tall in the browser and in
    game, pad mode excepted. Nothing for EldenNet to change; its goldens stay at the default.
    Taken with the pin of 0.2.80 (WHY§730): no golden moved.
- cp The third security review's fixes to the browser view (GraceUI 0.2.81) [done]
  - refs: GraceUI:D291
  - gives: GraceUI's D291, on main 2026-11-29 (5261dda; GraceUI's docs/eldennet-changes.md §113): a topic that only
    PC-only pages draw is kept off a paired device, marked or not; a gated page asks for nothing until its gate opens
    (Tools › Workshop under SP8 among them); a device's page data no longer names a PC-only page in an action's opens
    or a flow's next step; the log file's path guard catches more home folders and mount points. Nothing for EldenNet
    to change; at the pin that takes it, EldenNet marks the Workshop's own topics PC-only so its page data says so.
    Taken with the pin of 0.2.82 (WHY§735): all seven Workshop topics were marked already, none needed marking, and
    the gate was shown to hold everything back in 0.2.82's browser view.
- cq A fuzzer of a mod's page data (GraceUI main, no version) [done]
  - refs: GraceUI:D292
  - gives: GraceUI's D292, on main 2026-11-29 (95abf71): `grace_registration_fuzz` feeds any bytes to the path
    `register_pages` takes, and draws every page of a space the registry takes at two screen sizes; nothing may crash,
    throw, read past its memory or take over 25 s. Its seeds are GraceUI's own spaces. For EldenNet: run it at the
    next pin with our space's folders as seeds, and send Grace whatever it finds in GraceUI's part.
    Run at the pin of 0.2.82 (WHY§736): 1,578 runs in 600 s, 298 new inputs, no crash, hang or sanitizer report, with
    a longer input and timeout for our 138 KB seeds; BUILD.md says how. Its speed on a real space sent to Grace.
- cr The in-game rail collapsed where the menu is narrow (GraceUI 0.2.82) [done]
  - refs: GraceUI:D294
  - gives: GraceUI's D294, on main 2026-11-29 (7156df4; GraceUI's docs/eldennet-changes.md §114): under 1100 px of menu
    width at its scale, the in-game rail draws 56 px of marks, a category's icon or its first letter, with the open
    category's pages in a flyout. Never on a 16:9 or 16:10 screen; on 4:3 above a Menu size of about 1.3. Nothing for
    EldenNet to change: every category of ours has an icon (O149).
    Taken with the pin of 0.2.82 (WHY§735): no golden moved. O149's icons cover the ten main categories only; the
    foot, Docs and Content packs, gets `book` and `cube` (O156, 2026-11-29), in v0.3's eighth slice.
    Built in the eighth slice (engine fb09967, merged at 6ee5cd4; WHY§747).
- cs How a map's tiles reach the views: GraceUI's half of the map, settled and built for the browser (GraceUI 0.2.83)
  [done]
  - refs: GraceUI:D295, GraceUI:D296, GraceUI:D297, GraceUI:D298, GraceUI:D299, GraceUI:D300, WHY§734
  - gives: GraceUI's proposal 0016, settled on 2026-11-29 as D295 to D300 with EldenNet's answer (main 79b8e16;
    GraceUI's docs/eldennet-changes.md §115): `maps` in page data (protocol 1.24), each level with its scale; tiles asked
    for one at a time through `GRACEUI_EVENT_TILE` and `answer_tile` (ABI 1.12); heights on level 0's grid with coarser
    levels averaged by EldenNet, −32768 for a sample not shown and −32767 for no ground read; one revision a sheet; the
    name and the map's appearing from the revision topic; the 3D relief in the browser. Being built ahead of 1.1;
    EldenNet's own part is S17.1.d, on the floor §115 will name.
  - Built in GraceUI 0.2.83 (2026-11-29, main 62cecfb), the floor for maps: protocol 1.24, ABI 1.12, cap `tiles`. As
    built, at most 8 requests wait a space, not 16 (D298 amended: each holds one of the loopback listener's 16
    connections), the ninth told to come back (503); a wrong answer is refused and the request still waits within its
    10 s; `register_pages` refuses `maps` from a mod connected below ABI 1.12. The browser draws the relief; the in-game
    map (one texture per map, at most 2048 × 2048, composed from our tiles, each upload counted, G26 (a)) is next on
    GraceUI's side and needs nothing new of ours. The C mock can push a tile request and read the answer.
    Pinned in v0.3's eighth slice (WHY§746), with the vendored headers kept at ABI 1.11 until a map is declared.
    Done on GraceUI's side by 2026-11-29 with ct, cu, cw and cx; what is left is EldenNet's own, S17.1.d.
    GraceUI 0.2.106 (2026-11-30; GraceUI's docs/eldennet-changes.md §133), a review's fixes to the in-game map: a
    layer republished just before a press no longer reads past its items; a revision gained while the last composed
    no longer draws refused tiles as none; a new texture's copy waits for the frames still drawing the old one. When
    S17.1.d builds EldenNet's map it pins 0.2.106 or later, not 0.2.83. GraceUI 0.2.107 (2026-12-04; §134): with a
    pad, the moving map's footer names the pad's whole-map button (X) instead of the keyboard's key; S17.1.d pins
    0.2.107 or later.
- ct The map in the game's menu, from our tiles (GraceUI 0.2.84) [done]
  - refs: GraceUI:D301, GraceUI:D302, GraceUI:D303, GraceUI:D304, G26
  - gives: GraceUI's D301 to D304, on main 2026-11-29 (GraceUI's docs/eldennet-changes.md §115's note): the in-game
    map block draws one texture of GraceUI's own per map, composed on GraceUI's thread from the space's tiles, asked
    through the same `GRACEUI_EVENT_TILE` as a browser's, the first time the player opens a sheet at a revision and at
    the first opening after each new one, each upload counted (G26 (a)). For our sheets: level 2's 81 image tiles
    (2,086 px resampled to 2,048) and the heights' level 1, 441 tiles, about 522 requests a sheet a revision opened, 8
    waiting at most; at most three sheets hold a texture at once (48 MiB). A request for a revision no longer current
    is answered `GRACEUI_TILE_STALE`. Nothing for EldenNet to change now; S17.1.d's cache answers these as any view's.
    Taken with the pin of 0.2.87 (WHY§749), with 0.2.85 to 0.2.87: no golden moved.
- cu The in-game map in 3D (GraceUI 0.2.85) [done]
  - refs: GraceUI:D305, G27
  - gives: GraceUI's D305, by the owner's word on 2026-11-29 (G27's dated note): the in-game map's texture is drawn on
    the heights it was lit with, through the browser's orbit camera, dragged, turned, tilted and zoomed by mouse, keys
    or pad; a change of view uploads nothing. Our tiles, times and floor are unchanged (§115's note).
- cv Faster wrapped text and the fuzzer's three points (GraceUI 0.2.86) [done]
  - refs: WHY§736
  - gives: on main 2026-11-29, GraceUI's answer to EldenNet's fuzz run (WHY§736): wrapped text finds each line's end
    by doubling and halving, with the same breaks as before; a glyph is looked for at its offset first; the page-data
    fuzzer lays out only the tabs a page has; `fuzz_seeds.py` warns of a seed past 65536 bytes, and BUILD.md gives the
    flags for a large space. GraceUI's own spaces run 72 a second in the fuzz build (40 before). For EldenNet: rerun
    the fuzzer on our seeds at the next pin and send Grace the runs a second.
    Rerun at the pin of 0.2.87 (WHY§751): 8,098 runs in 600 s, 13 a second where it was 2, no finding.
- cw A key that opens a mod's page: the map key (GraceUI's proposal 0017; GraceUI 0.2.87) [done]
  - refs: G25, GraceUI:D306, WHY§739
  - gives: GraceUI's proposal 0017 (2026-11-29), G25 (a)'s input side: a page key (ABI 1.13, cap `page-keys`), a
    hotkey with `opens` set to a page of the mod's own space. The first press opens the menu on that page, masked; a
    second press there closes the menu and reaches the game; a hold of 500 ms (EST) closes it and unmasks the held
    key; paused and resumed by the mod with `set_hotkey_enabled`. EldenNet's answers are in WHY§739; its own part
    (register the key with `opens` = the Map page, paused unless the map key is set to open GraceUI's map) is S7.9.c's.
    Built in GraceUI 0.2.87 (2026-11-29, main da57c64; D306, GraceUI's docs/eldennet-changes.md §116) with our answers:
    `graceui::Api::register_page_key`, default G, a pad chord refused; armed only while the page is among the game's
    view's pages, from the spaces' registry; the second press reaches the game and stays shown to DirectInput until
    released (invariant 8's one exception, named in GraceUI's CLAUDE.md). The hold is not built until our in-game check.
    Pinned at 0.2.87 (WHY§749); EldenNet registers no page key until its Map page (S7.9.c).
- cx The map's layers: marks, trails, areas and labels (GraceUI's proposal 0018; GraceUI 0.2.88) [done]
  - refs: GraceUI:D91, GraceUI:D89, GraceUI:D95, GraceUI:D96, GraceUI:D307, GraceUI:D312, WHY§740
  - gives: GraceUI's proposal 0018 (2026-11-29, protocol 1.25), D91's remaining part: layers declared in page data
    under each map, their items in state topics (points in level 0's pixels, `t` in play seconds), a tooltip, a detail
    pane as a topic family's member (D215), a timeline filtered by GraceUI under `now_topic`, and `new` with a
    `seen_command`. EldenNet's answers are in WHY§740 (a trail as a topic family, `shown_ms`, no guessed heights);
    its own part, the projection that publishes the layers, is S17.1.d's.
    All six answers taken by GraceUI on 2026-11-29, to be built as protocol 1.25: a lines layer's topic may be a family
    (up to a million points across a layer), `seen_command` carries `{map, shown_ms}`, and a point over a height not
    shown sits flat at the datum, with a test.
    Built in GraceUI 0.2.88 (2026-11-29, main be72e94; protocol 1.25; D307 to D312; GraceUI's eldennet-changes.md
    §117, its modders' guide's "A map's layers"): a lines layer's `family` takes a body of `parts` (at most 64 member
    keys, each under 256 KiB), and an id seen before in a layer is left out, so each stretch's lines need ids of their
    own; a section holding only blocks bound to a `detail_family` stays hidden until an item is chosen, so the map goes
    in a section of its own; `seen_command` fires whenever the map stops being shown. In game, until marks become atlas
    quads, only the walked item draws its line icon and glow, the rest discs of their tone; a new thing keeps a still
    ring until the map is first moved; areas are flat, outlined up to 64 corners; past 4,200 vertices the farthest
    items are left out. Glow's level (D95's full, soft or off) reaches the map as a setting key on the map (WHY§740).
    GraceUI 0.2.89 (D313, main 4a04675; §118): the marks are baked into the shared atlas at warm-up, so in game every
    mark draws its layer's icon and still glow, as in the browser, about ten times as many in the same budget. Glow's
    level comes as 0.2.90 (protocol 1.26, D314): the map's `glow` names a choice setting (full, soft at half its
    alpha, off with the walk's focus ring kept).
    Built in GraceUI 0.2.90 (2026-11-29, main 3d6f360; protocol 1.26; D314; §119): `glow = "map.glow"` in our
    `[[map]]`, its choices full, soft and off (the lint checks them); a change redraws the map at once in both views.
    Next, 0.2.91: every sized test export fills up to the caller's own `size`, so an older `graceui_test.h` keeps
    working against a newer test DLL (WHY§749).
    Built in GraceUI 0.2.91 (D315, main fcf4a74; §120): each sized test export writes as far as the caller's `size`
    reaches and refuses only a size below its struct's first form; the release build has no test exports.
    GraceUI 0.2.92 (D316, main 152f743; §121): a trail in game is kept in runs near the frame, thinned to 3 px, drawn
    as one stroke with its glow at eight vertices a point, and placed coarser before anything is left out, so a trail
    of 10,240 points in forty parts draws whole; keep publishing it in parts.
    GraceUI 0.2.93 (D317, main 66bdbd6): an area's triangles are found once, when its item is read, not at every
    layout; nothing for EldenNet.
    GraceUI 0.2.94 (D318, main 27fcb96; §122): every area has its outline in game, past 64 corners too; nothing for
    EldenNet.
    GraceUI 0.2.95 (D319, main 3933909): the browser thins a line to 1.5 CSS px and strokes it as one path (a fading
    one as eight bands), keeping lines that cross the canvas from off it; nothing for EldenNet.
    GraceUI 0.2.96 (D320; §123), a security review's fixes to the map route: a map drawn only on `pc_only` pages keeps
    its layers' topics, `now_topic`, revision topic and `seen_command` on this PC; the tile cache holds 8,192 entries
    at most besides 32 MiB; a paired device holds at most 4 of a space's 8 waiting tile requests. Nothing for EldenNet.
    Pinned at 0.2.93 in v0.3's tenth slice (WHY§756), 0.2.88 to 0.2.93 together: no golden moved.
- cy HDR in game (GraceUI 0.2.97) [done]
  - refs: GraceUI:D321, WHY§757
  - gives: GraceUI's D321, on main 2026-11-29 (GraceUI's docs/eldennet-changes.md §124): everything GraceUI draws,
    EldenNet's panels and notices among it, is composited into an HDR back buffer (scRGB for a 16-bit float buffer,
    HDR10 for a 10-bit one when the display is in HDR or `ui.hdr` is on), scaled to `ui.paper_white_nits` (203 by
    default); the menu's backdrop is opaque in HDR. Nothing for EldenNet: panels stay sRGB, and NPC §10.7's HDR rules
    are GraceUI's since G15. Which format and colour space the game's swap chain takes with its own HDR option on and
    off is not known (WHY§757); a spike step for the compatibility matrix's HDR machine would tell.
    GraceUI 0.2.98 (a note on D321): nothing of the HDR path is made or rebuilt while the buffers are empty (a game
    minimised), which had turned the path off for the session. GraceUI 0.2.99 (D322; §126) is that spike step: its
    log names the back buffer's format and the display's colour space at the first Present and after each
    ResizeBuffers; the test state reports `buffer_format`; the spike observer and report.py record them; run A1 gains
    an optional last step on an HDR display (`hdr_menu=yes|no`). For EldenNet: take 0.2.99's test build and
    `tools/grace-spike/` at the next repack of the spike package, and ask the owner then whether their display has HDR.
    GraceUI 0.2.101 (D324; §128), a review's fixes: on auto, a float buffer on a display not in HDR is drawn at
    sRGB's 80 nits; the display's colour space is read again at the next ResizeBuffers after Windows' HDR switch; the
    test build publishes a new format only with the path drawn for it. Nothing for EldenNet.
- cz A mod's lines in GraceUI's log (GraceUI 0.2.100) [done]
  - refs: GraceUI:D323
  - gives: GraceUI's D323, on main 2026-11-29 (ABI 1.14, cap `log`; GraceUI's docs/eldennet-changes.md §127): the log
    slot, typed since ABI 1.0, writes a mod's line into GraceUI's log through its ring and scrub, within a budget (32
    lines at once, then 8 a second). Nothing for EldenNet: it keeps its own log (`eldennet.log` and its Logs page), and
    its fake GraceUI's stub of the slot is its own; that stub follows the mock's answer at the next pin.
- da Reveal fades and new rows' tints (GraceUI 0.2.102) [done]
  - refs: GraceUI:D325
  - gives: GraceUI's D325, on main 2026-11-29 (protocol 1.26 and ABI 1.14 unchanged; GraceUI's
    docs/eldennet-changes.md §129): in game a section's body, a row's drawer, Quick switches, the capture modal and a
    sheet fade in over 100 ms and close at once, with no fade under Reduce motion; a live feed's rows that arrive after
    the view's first answer get a tint for a second, fading over 300 ms (never a feed's history, never a log_tail),
    and the browser follows by seq. A fix: the menu's next wake is worked out after the layout, so a timer that the
    layout first shows no longer waits for the idle wake. Nothing for EldenNet: its live feeds take the tint as they
    are, a log tail none; the test build's menu state gains three fields at its end, taken at the next pin.
- db Typing a slider's value on a pad (GraceUI 0.2.103) [done]
  - refs: GraceUI:D326
  - gives: GraceUI's D326, on main 2026-11-29 (protocol 1.26 and ABI 1.14 unchanged; GraceUI's
    docs/eldennet-changes.md §130): on a pad, where Steam's floating keyboard can be shown, A on a focused slider
    opens its type-a-value field with Steam's keyboard in numeric mode beside it ("A  Type" in the footer); if Steam
    declines, A opens nothing on sliders for the rest of the session. Nothing for EldenNet: its number settings take
    it as they are. Checked by GraceUI's harness alone, against its Steam stand-in: the owner tests with keyboard and
    mouse only.
- dc Narrow tables fold their last columns into the row's drawer (GraceUI 0.2.104) [done]
  - refs: GraceUI:D327
  - gives: GraceUI's D327, on main 2026-11-29 (protocol 1.26, page data and ABI 1.14 unchanged; GraceUI's
    docs/eldennet-changes.md §131): while a table's columns would be narrower than `table.column.min` (96 px at the
    effective scale, a size token both views read), its last plain columns move into each row's drawer, one at a time
    from the end; the first column, a switch's and a row secret's stay. For EldenNet: its tables put the columns that
    matter most first (PAGES' table descriptions are checked against this at the next pin); nothing else.
    GraceUI 0.2.105 (dated notes on D325 and D327), a review's fixes: a live feed folded, on another tab or under
    Reduce motion no longer tints what came meanwhile; no tint past a page's eighth; a dropped slider entry no longer
    takes the next key; a narrow table's layout keeps the focus in view; the browser counts the drawer's mark column.
    Checked at the pin of 0.2.111 (engine f3a0b1f, 2026-12-04; WHY§897): only AI › Providers' table folds in game, its
    two last columns into the drawer, and no table's column order needed a change.
- dd GraceUI › Log, the session's log lines on a page of their own (GraceUI 0.2.105) [done]
  - refs: GraceUI:D328, GraceUI:D323
  - gives: GraceUI's D328, on main 2026-11-29 (ABI 1.14 and protocol 1.26 unchanged; GraceUI's
    docs/eldennet-changes.md §132): GraceUI's own space gains a Log page, between Compatibility and About, in both
    views and on this PC alone: the newest 500 lines GraceUI and its mods wrote this session, with a search, a line
    that seems to name a place on the PC left out as in the file. Nothing for EldenNet: its own log stays its Logs
    page; its lines through GraceUI's log slot (D323) would show there under its id once it writes any.
    Since S13.2.l (2026-12-05) EldenNet writes a few there: at connect and GraceUI's refusals (WHY§972).
- de A code block wraps its lines in both views (GraceUI 0.2.111) [done]
  - refs: GraceUI:D332, GraceUI:D331, WHY§883, WHY§885
  - gives: GraceUI's D332, on main 2026-12-04 (protocol 1.26 and ABI 1.14 unchanged; GraceUI's
    docs/eldennet-changes.md §138): a document's code block and a report preview's code field wrap each line to their
    width, a break after a space or inside a word wider than the line, each continuation drawn two characters in, a tab
    as four spaces; in game only the lines in view are drawn, and the browser keeps each line's own text for copying.
    Nothing for EldenNet to change: AI › Payloads reads whole in game from its next pin (WHY§883's Later line), which
    takes 0.2.108 to 0.2.111 together, with 0.2.110's lint of page data by minor (D331; WHY§885).
    Taken on 2026-12-04: the engine pinned GraceUI 0.2.111 (main aff589f; f3a0b1f, merged at 478c8db; WHY§897, §898),
    0.2.94 to 0.2.111 at once. D331's lint passes on EldenNet's page data at minor 22 (newest field 1.22); the floor
    stays 0.2.70; AI › Payloads' in-game goldens moved by the wrap and AI › Providers' by D327, no browser golden.

- df One structure golden for both views, U6 (GraceUI 0.2.112) [done]
  - refs: GraceUI:D333, GraceUI:D252, GraceUI:D254
  - gives: GraceUI's D333, on main 2026-12-04 (protocol 1.26, ABI 1.14 and graceui.h unchanged; GraceUI's
    docs/eldennet-changes.md §139): grace-view dumps each page's focus stops in order, with label, value and state, and
    the browser's DOM must equal it line for line. Its fixes: in game a setting's row writes its effect timing faint
    after its badge, as the browser did; the browser's Quick switches follow the open page's space; in game a table
    read a page at a time shows its filter bar first; both views' search field reads "Search pages and settings".
    For EldenNet: nothing to change; at the next pin, its in-game goldens and preview shots of rows whose effect is
    not now are checked for a crowded line. Next on GraceUI's side: the same check over any space, EldenNet's included.

- dg The structure check over any space folder, EldenNet's pages included (GraceUI 0.2.113) [done]
  - refs: GraceUI:D334, GraceUI:D333
  - gives: GraceUI's D334, on main 2026-12-04 (protocol 1.26, ABI 1.14 and graceui.h unchanged; GraceUI's
    docs/eldennet-changes.md §140): grace-dev's structure dump and the browser's check:space take a space folder. Grace
    ran it over EldenNet's pages at feat/engine 382820f (19 pages, minor 22): both views agree line for line at
    increments 0.2 and 1.0, 426 lines, so U6 holds for EldenNet's pages with nothing published; the pages are
    unchanged at 12d54e9. Pages with published rows, cells and editors are not compared yet. For EldenNet: nothing to
    change; at the next pin, the two commands join the pin's checks, with grace-dev's output as the golden.

- dh GraceUI's folder checked at start, a half-copied install named (GraceUI 0.2.114) [done]
  - refs: GraceUI:D335, GraceUI:D83
  - gives: GraceUI's D335, on main 2026-12-04 (protocol 1.26, ABI 1.14 unchanged; GraceUI's docs/eldennet-changes.md
    §141): before reading its fonts, graceui.dll checks every file its graceui.toml lists outside web/ by size and
    SHA-256, leaves out a font that fails, and names the files in one notice, never a path; a folder with no
    graceui.toml is not checked. GraceUI's own space publishes graceui.compatibility, EldenNet's line among the
    connected mods. For EldenNet: nothing to change; the launcher's check before start (D83) stays first, and the
    spike packager already copies GraceUI's folder whole with its graceui.toml and checks each file against it.

- di The structure golden with published data, U6 (GraceUI 0.2.115) [done]
  - refs: GraceUI:D336, GraceUI:D334
  - gives: GraceUI's D336, on main 2026-12-04 (protocol 1.26, ABI 1.14 unchanged; eldennet-changes §142): a second
    structure golden covers every published stop (table rows' controls, master lists, editors, document links,
    reports and the map), and the game's menu and the browser agree on every one. For EldenNet: nothing to change;
    Grace's offer of a published option for grace-dev and check:space --structure stays open until EldenNet's pages
    need it.

- dj The spike report reads each run's files for anything personal, and run C (GraceUI 0.2.116) [done]
  - refs: GraceUI:D337
  - gives: GraceUI's D337 (eldennet-changes §143): report.py's nothing_personal scans each run's report, log and faults
    file for a path, a user's folder, an e-mail address, a SteamID, a key or a non-loopback address, and names a hit by
    kind, file and line, never by its text (U8). Run C, optional and about three minutes, renames NOTICE.txt, reads the
    notice and Compatibility, and renames it back (U9).

- dk The menu's and the panels' frames measured in game; each holder's closes counted (GraceUI 0.2.117 to 0.2.119, 0.2.121) [done]
  - refs: GraceUI:D338, GraceUI:D339, GraceUI:D340, GraceUI:D342
  - gives: GraceUI's D338, D339, D340 and D342 (eldennet-changes §144 to §146 and §148), test build only. menu_cost
    keeps the menu's frames apart (U4, menu open: A0 to A4's step 3 holds the menu open 20 s); exit_paths counts each
    holder's closes by kind and way out (U3: run B gains step 8, quit moves to step 9; the F11 view's and the chat
    box's closes are counted, and no rule reads them yet); panel_cost keeps the frames that drew a mod's panel with
    the menu closed (1000 us for all panels together; step 4 holds the F11 view open 20 s); menu_opening keeps the
    worst of the first five frames after F5 (1200 us, 2250 us on a Steam Deck). Under Wine's software renderer the
    harness reads 1543 and 1651 us for those frames at 1920x1080, over the budget; the owner's run judges it, and a
    failure there is GraceUI's work. For EldenNet: carry the newest test build and its
    grace-spike.dll together at the next spikes repack, with GraceUI's spike README as it is.

- dl The browser view in GraceUI's own faces (GraceUI 0.2.120) [done]
  - refs: GraceUI:D341
  - gives: GraceUI's D341 (eldennet-changes §147): the browser view loads Cinzel, EB Garamond and Noto as subset WOFF2
    files (241 KiB, web/assets/) before it first draws; until then it drew in system fonts (WHY§931, §932). For
    EldenNet: pages unchanged; if the launcher compiles the web app in (G29's memory-file route), it carries every file
    of web/dist/, the faces among them.

- dm The cursor read where input is granted, not in the holder's first frame (GraceUI 0.2.122) [done]
  - refs: GraceUI:D343
  - gives: GraceUI's D343 (eldennet-changes §149): dk's menu_opening over budget was GraceUI's own cost. At a new holder
    of the mouse the present thread called GetCursorPos and ScreenToClient, each a round trip to Wine's server (0.3 to
    1.2 ms; Proton is Wine). The thread that asks for input now reads the cursor just after its grant; the worst opening
    frame reads 0.28 to 0.86 ms under Wine (WHY§935). For EldenNet: nothing to change; a request_input made on
    EldenNet's own thread makes the two calls there. The next spikes repack carries 0.2.122's test build and
    grace-spike.dll in place of dk's, with the README unchanged.
- dn The idle server sleeps, and two notes in the modders' guide (GraceUI 0.2.123) [done]
  - refs: GraceUI:D345
  - gives: GraceUI's D345 (eldennet-changes §150): grace-serve's I/O thread woke every second, its wait capped at
    1000 ms; it now waits for the earliest of a connection's timers, a live upload ticket's expiry or the home
    network's 10 s address check, else for a socket or its wake alone (ServerStats gains `wakes`; an idle server stays
    asleep 1.5 s in the suite). The guide says request_input with the mouse reads the cursor on the calling thread,
    and that every word is drawn in GraceUI's faces in both views. No protocol or ABI change (1.26, 1.14). For
    EldenNet: nothing to change; the launcher's grace-serve (G29) gets the quiet server, and the spikes repack keeps
    0.2.122's test build, since 0.2.123 changes nothing the runs measure.
- do An independent review's findings on 0.2.120 to 0.2.123 fixed (GraceUI 0.2.124) [done]
  - refs: GraceUI:D346
  - gives: GraceUI's D346 (eldennet-changes §151; PR 269, merged at 751c8fa): the test build's exit_paths fails if
    characters, mouse or raw input reach the game while a holder holds, not only presses; menu_opening counts a reopen
    during the menu's fade-out as an opening, and an older test build reads as one before 0.2.121 by its header's
    version; the report's privacy scan finds IPv6 addresses and no longer takes a version such as v1.2.3.4 for one.
    In game, a mouse holder's starting cursor is read after its confinement, and an older grant's note can no longer
    overwrite a newer one's. No protocol or ABI change (1.26, 1.14). For EldenNet: nothing to change; the next spikes
    repack takes 0.2.124's test build, whose checks are stricter.
- dp The local server with one tab measured, and the browser view's fourth security review (GraceUI 0.2.125) [done]
  - refs: GraceUI:D347, GraceUI:D348
  - gives: GraceUI's D347 (tests only): a DOM test serves through the real grace-serve with one tab on a live page at
    20 times the demo's pace; the whole process took 10 to 20 ms of processor time in 10 s (0.1 to 0.2% of one core,
    against §8's 1%). D348 (eldennet-changes §152; PR 273, merged at 9e94ec3): a review of everything browser-facing
    since 0.2.96 found nothing high or medium and two low findings, both fixed. The server and the host read
    graceui.toml's names by one rule, so a list one refuses the other refuses too; the log file and the Log page leave
    out a line that seems to name an address other than loopback's, an e-mail address, a SteamID or a key, as one that
    names a path, and four numbers joined by dots count as an address unless "v" or "version" stands before them. No
    protocol or ABI change (1.26, 1.14). For EldenNet: nothing to change; its log lines hold none of those shapes
    (WHY§972), and its launcher only reads the list the release tool writes. The next spikes repack takes 0.2.125's
    test build, whose report scan also finds an IPv4 address before a full stop.
- dq Panels moved in place, and EldenNet's use of the ABI reviewed (GraceUI 0.2.126) [done]
  - refs: GraceUI:D350, GraceUI:D176, WHY§999
  - gives: GraceUI's D350 (ABI 1.15; protocol 1.26 unchanged): set_panel_bounds moves one of a mod's panels in place,
    keeping its id, whether it is shown, its last list and any input holder, and takes none of the mod's 16 panels;
    read behind has_cap("panel-bounds"). With it, Grace's review of EldenNet's use of the ABI (ten points). EldenNet
    pinned 0.2.126 (main 31c74ab; 4ded638), the floor unchanged, and answered the review (2b070d0; merged at
    c298d90): one set of panels for the session, moved in place at a display or Menu-size change, today's path kept
    without the cap or when a move is refused; holder events routed by grant; a holder lost with GraceUI closed once;
    notice text cut on a character's start; F11 and the Mark read again when rebound; fonts from the GraceUI copy that
    answered connect; the launcher's check reports files present but not listed. Point 3 (FULL notices retried) was
    done already (S13.2.m). The fake GraceUI now answers as grace-host does. The fake game's GraceUI cases wait for a
    Windows test build of GraceUI.
- dr A mod's Dear ImGui drawn at its scale, and hello-panel following the display (GraceUI 0.2.127) [done]
  - refs: GraceUI:D351
  - gives: GraceUI's D351 (eldennet-changes §155; ABI 1.15 and protocol 1.26 unchanged): graceui_imgui.hpp's `build`
    puts vertices and clips in the panel's pixels as Dear ImGui's own renderers do, and `feed` divides the pointer by
    the framebuffer scale; with Dear ImGui's defaults nothing changes. For EldenNet: nothing required, since none of
    its contexts sets DisplayPos or DisplayFramebufferScale (checked 2026-12-05); its F11 view may follow the content
    scale later through set_panel_bounds (dq). Pinned with the next GraceUI change EldenNet needs.
- ds The in-game review's fixes: the log's scrubs judge a mod's whole text (GraceUI 0.2.128) [done]
  - refs: GraceUI:D352, GraceUI:D348
  - gives: GraceUI's D352 (eldennet-changes §156; ABI 1.15 and protocol 1.26 unchanged): the `log` slot judges a mod's
    text whole before cutting it, and leaves out a line that seems to name a key by its name (a name ending in token,
    secret or password, then `:` or `=` and 8 or more characters) or by a provider's key shape. For EldenNet: nothing
    to change. Its lines to the slot are the overlay's few in fixed words (what connect made, a hotkey taken, the
    faces, the refused count; S13.2.l); the recorder's key=value lines go to its own Log page, not the slot (checked
    2026-12-05). Pinned with the next GraceUI change EldenNet needs.
- dt The menu as a desktop: windows that mods open, which the player moves, sizes and closes (GraceUI 0.2.129) [done]
  - refs: G46, WHY§1082
  - gives: GraceUI's G46, the owner's desktop request (eldennet-changes §157; ABI 1.16, protocol 1.26 unchanged):
    create_window and open_window, answered at once as request_input is; each window's place remembered, and the
    menu in a movable frame with the game visible around it. For EldenNet: nothing required. The chat box, choices
    and subtitles stay panels on the game screen; while the desktop is open request_input is refused naming
    "graceui", as it was while the menu was open, and EldenNet already takes a refusal (D77). The F11 view could
    become a window later, kept open beside the pages; not taken now. The cursor's confinement runs on GraceUI's own
    thread, so the clip race of 0.2.128 is gone. Pinned with the next GraceUI change EldenNet needs.
    The desktop's in-game check comes through the spike package (GraceUI D358, eldennet-changes §158; main 925ef41,
    graceui.dll still 0.2.129): grace-spike.dll's F8 opens a window test, and report.py's window_test is needed for
    run B with a 0.2.129 or later test build (window_windowed and window_pad optional; the owner has no pad, so
    window_pad stays unanswered). The next spike package takes both at or after 925ef41, and its README's run B
    points to GraceUI's step 9. F8 is free in EldenNet; nothing in its code changes.
    Packed and sent on 2026-12-06 as 0.1.0-spikes.7 (engine 003aa9fb; GraceUI main 202143d, graceui.dll 0.2.129's
    test build and its grace-spike.dll). Run B's tester's panel and README gained GraceUI's step 8 (the ways out, D339)
    and step 9 (the window test), with Quit as step 10 and every pad part optional. Before it left: the sums, help and
    version under Wine; the launcher's 72 tests; the seven package cases (A4 on its second try, WHY§1082); report.py
    on each case's spikes folder, with no verdict failed; GraceUI's spike, desktop, typing, input and menu scenarios
    on the same build (menu-mouse on a 1920 by 1080 screen); and the sweep. Waiting on the owner's run B.
- du A table column's tag, and the journey graph's two halves, pinned (GraceUI 0.2.130 to 0.2.132) [done]
  - refs: GraceUI:D360, GraceUI:D361, GraceUI:D362, O210
  - gives: GraceUI's D360 (eldennet-changes §160, protocol 1.27): a column's `tag` shows a row's member as a chip
    after its words; EldenNet's roster now shows the Boss tag after the name and keeps it as a drawer column for the
    filters. D361 and D362 (§161 and §162, protocol 1.28 and unchanged): the `graph` component, drawn in 3D in the
    browser and in game from the same page data, the journey graph's two halves for S14.3.b. Pinned on 2026-12-06 at
    GraceUI's main 861679a (0.2.132) in feat/engine ccb183c: the floor stays where it was until the graph's page data
    lands, and the vendored headers stay 0.2.126's at ABI 1.15, since the desktop's windows (ABI 1.16, dt) are not
    taken. The GCC build passed, 59 of 59 tests with the page lint, the preview and the browser check against that
    GraceUI; the Windows toolchains wait for the next full check.
- dv A graph's body in parts, a scoped graph and six icons, pinned; the floor moves to 0.2.133 [done]
  - refs: GraceUI:D363, GraceUI:D364, GraceUI:D365, WHY§1120
  - gives: GraceUI's D363 to D365 (eldennet-changes §163, protocol 1.29): a graph's topic names its parts, each a
    member of a family of its own, with the node and link limits counted across bodies and each body within 256 KiB
    (D361's 384 KiB corrected); a family topic drawn on a scoped page; the person, pin, swords, candle, flame and
    broken icons. Pinned on 2026-12-06 at GraceUI's main dfda08d (0.2.133) in feat/engine 05a2ad5, with the
    journey graph's page (S14.3.b): its family topic on a scoped page and its icons are refused by an older
    registration, so the floor moves from 0.2.70 to 0.2.133 and the page data's minor to 29, and the launcher's
    graceui.toml fixture is the one 0.2.133's writer writes. The vendored headers stay 0.2.126's at ABI 1.15. The GCC
    build passed, 59 of 59 tests with the page lint, the preview and the browser check against that GraceUI; the
    Windows toolchains wait for the next full check.
- dw A long journey's parts paced to a tab and drawn to their end in game, links faint at rest, pinned [done]
  - refs: GraceUI:D366, GraceUI:D367, WHY§1120
  - gives: GraceUI's D366 and D367 (eldennet-changes §164, no protocol change), from K43's figures: a tab is sent a
    part's state only while its send queue has room, so the 300-hour case's 809 KB no longer closes it; in game every
    node is at least a dot and the long journey is drawn from its start to its last moment within the page's share of
    vertices; links are faint at rest, whole for the node hovered or chosen; the focus, the open card and the camera's
    anchor are kept by a node's id when a body changes. Pinned on 2026-12-06 at GraceUI's main 6516e16 (0.2.134) in
    feat/engine 431aa1b; the floor stays 0.2.133, parts stay at 500 moments at most, and the Journey page's preview
    golden moved by its one link, now faint. The GCC build passed, 59 of 59 tests with the page lint, the preview and
    the browser check against that GraceUI; the Windows toolchains wait for the next full check.
- dx A graph's chains, their rows and a private detail family, and the pictures' capture, pinned; the floor moves to
    0.2.135 [done]
  - refs: GraceUI:D368, GraceUI:D369, WHY§1126, WHY§1128
  - gives: GraceUI's D368 (eldennet-changes §165, protocol 1.30): a graph's chains in its bodies, laid out as detached
    strands about the time axis, each with a row of numbered steps in the graph block whose title frames its chain,
    and a private detail family; and D369 (§166, ABI 1.17): a mod's pictures, captured from the frame before the
    overlays GraceUI knows of draw, kept in GraceUI's store and forgotten by a key's prefix, with the player's switch
    in GraceUI › Installed mods. Pinned on 2026-12-06 at GraceUI's main 1d1c1be (0.2.136) in feat/engine 058c523,
    with the Journey as chains (S14.3.c): a body's chains and a private family are refused below protocol 1.30, so
    the floor moves from 0.2.133 to 0.2.135 and the page data's minor to 30, and the launcher's graceui.toml fixture
    is the one 0.2.136's writer writes. The vendored headers stay 0.2.126's at ABI 1.15 until the pictures are taken
    (S14.3.e). The GCC build passed, 59 of 59 tests with the page lint, the preview and the browser check against
    that GraceUI; the Windows toolchains wait for the next full check.
    Later (2026-12-07, S14.3.e): the vendored headers moved to 1d1c1be's (ABI 1.17) for the pictures. At engine
    ca43d0a GCC passed, and MinGW and clang-cl built with no warning, their programs passing under Wine and MinGW's
    suite with them; clang-cl's full suite was under way, its two older failures mended (WHY§1131). It passed the
    same day (151 of 161; the other ten are the unit programs ctest cannot start directly, each passed under Wine), and
    feat/engine moved to ca43d0a.
- dy A step's picture in the graph and a quotation block, pinned; the floor moves to 0.2.137 [done]
  - refs: GraceUI:D370, GraceUI:D371, GraceUI:D372, WHY§1132, WHY§1134
  - gives: GraceUI's D370 to D372 (eldennet-changes §167, protocol 1.31): a graph's node may name `image`, a picture
    key of the mod's, worn as its face in the browser on this PC and in its step's row, fetched from GraceUI's store
    by a route of its own; in game the newest 210 composed into one texture at the page's opening (G47); and a
    document's quotation block. Pinned on 2026-12-07 at GraceUI's main 36d9117 (0.2.137) in feat/engine 1b7b5fe
    (6c01652 with WHY§1134's check), with a step's picture (S14.3.e): a node's `image` is refused below protocol 1.31,
    so the floor moves from 0.2.135 to
    0.2.137 and the page data's minor to 31; graceui_test.h is 0.2.137's, the lint's pins and the launcher's
    graceui.toml fixture move with the commit, graceui.h is unchanged (ABI 1.17). The quotation is not taken yet. The
    three toolchains passed (GCC 59 of 59 with the page lint, the preview and the browser check against that GraceUI;
    MinGW and clang-cl with their unit programs under Wine; one scenario's check mended, WHY§1134).
### S11.3 EldenNet v0.2

- S11.3.a The LLM client in the DLL (built in S8.1.a and g; set up on F5 › AI or in the config files, no wizard
    until v0.6), the chat box, input capture and gating, the talk observer [done]
  - refs: DESIGN§8, DESIGN§11, WHY§364, WHY§399, WHY§400, WHY§404, WHY§418, WHY§419, WHY§420, WHY§421, WHY§442
  - gives: built offline on 2026-11-22 (WHY§364; engine b045026 to b4451c8), on the fake game and a scripted model:
    the core's chat requests sent through en-llm's handle in the DLL with their stop sequences, its cancels, and the
    dialogue slot's health for L3 and L4; the conversation's states, timers, draft, queued line and endings; gating by
    conversable and safe_context, target rules 3 to 5 and the talk observer failing closed, each clause tested alone
    on a simulated clock (WHY§418 to §422). Waits for the game: real snapshots from Lodestar's reader (S10.1.k) for
    the HUD, the pop-up, the talk camera, teams and distances, then S4 and S3 in game (S11.1.a, b). Left: a refused or
    not-now toast that names the holder (WHY§442); target rules 1 and 2 (f), 0 with the own-initiative lines (S12.1.c)
    and 6 with the call-out (S15.1.a); the mute state's sources (`speech.toml`, `types.toml`); a second Escape
    (S11.4.d, dropped on 2026-11-23, WHY§461). By O108 (2026-11-22, the owner) a game banner stops the box opening but never closes an open one, which
    holds its pages: the core's gate changed to match on 2026-11-23 (engine a7f8509).
    The polish on 2026-11-23 (engine merge 5ec1555; WHY§493 to §495, §497): the second Esc's rule removed (G39 (c));
    the refusal's toast names the holder by GraceUI's id, and not-now by its reason (its words approved, O110);
    `features` and `range` reach the core from settings.toml and the pages.
    Title changed on 2026-11-27 from "config file only": since S11.4.a's second to fifth slices (G34, approved as O95;
    O98, O99, O104), a v0.2 player sets providers, keys and models on AI › Providers and AI › Models.
    Left on 2026-11-27, overtaking the list above: none of its own. The refused toast is built (the polish, engine
    5ec1555; O110); the second Escape was dropped (G39 (c)); the mute state's sources go with S13.2.b (`types.toml`)
    and S1 (`speech.toml`, S10.1.c). In game it waits for S10.1.m's HUD, menus and talk camera; teams and position
    are confirmed already (WHY§614, WHY§654).
    Status on 2026-11-27: done. Built and polished offline (engine b045026 to b4451c8, a7f8509 for O108, then 5ec1555;
    WHY§364, WHY§418 to §422, WHY§493 to §497). What is left belongs to other parts: target rules 1 and 2 (f), 0
    (S12.1.c) and 6 (S15.1.a); S10.1.m's fields in game; S4 and S3 (S11.1.a, b).
- b The prompt, the sanitizer and lint, pages, and commit on display [done]
  - refs: DESIGN§8.3, DESIGN§8.4, DESIGN§8.5, WHY§402, WHY§403, WHY§409, WHY§412, WHY§414, WHY§415, WHY§427, WHY§432
  - gives: built offline on 2026-11-22 (WHY§364): the prompt's blocks in en-prompt's syntax, rendered from the
    persona's record within their caps and trim (WHY§403, §414, §428 to §430); the sanitizer (WHY§409 to §411); the
    lint with `banned.toml` and the safety list kept as fingerprints (O107; WHY§412, §413), one regeneration and the
    deflection ring; the pager's caps, lazy sealing and holds (WHY§415); commit on display into v0.2's event log, kept
    in memory behind the store's interface (WHY§364 (7)); `render-prompt --fixture`, the prompt goldens and a fuzzer
    for the sanitizer. Waits for the game: block 9's scene from Lodestar's reader (S10.1.k), which has the time of day
    alone so far (WHY§421). Left: the safety list's entries (h); a queued line that waits for a one-page reply's hold
    (WHY§432); a narrower "Name:" rule, judged once the eval counts its removals (WHY§410); each page written to the
    store with v0.3's log (S12.1.a).
    The queued line goes once the stream ends with the last page up (2026-11-23, WHY§494).
    Status on 2026-11-27: done. Built offline (WHY§364, WHY§403, WHY§409 to §415), the queued line's hold closed
    (WHY§494). Left to other parts: the safety list's entries (h); the count of the sanitizer's "Name:" removals, which
    goes with e's eval, before the narrower rule is judged (WHY§410); the pages written to the store (S12.1.a); block
    9's time of day in game, once the clock field is confirmed (a lead so far, WHY§657).
    Block 9's scene (2026-12-24, engine 2d7b0afb; WHY§1707, WHY§1708): in play it held the hour alone until then. It now
    tells the place, who stands near and how the Tarnished looks, and each speaker names only those it knows.
- c One pilot persona, in memory only, with the world view, what it knows and its road; news raised as O28
    sets [done]
  - refs: DESIGN§10.6, O10, O28, WHY§418, WHY§424, WHY§1051
  - gives: on 2026-11-22 the test persona was built: invented, `test_only`, built into the core's content and bound to
    the fake game's invented character through the tests' overrides, in the tests' realm alone (WHY§418, §423). The
    pilot persona and `known(P)` are not; the truth tables wait for `known(P)` (WHY§424).
    Built offline on 2026-11-23 (engine 5d6577e; WHY§471 to §475): the pilot Kalé (`content/eldenring/personas/
    kale.toml`, drafted with help, its review pending) with the world stages, tracks, regions and the catalogue's
    aliases as unverified leads; `known(P)` passes the truth tables for both personas at the eight states. Waits for
    the owner: the review, field by field (O43, O45, O46; its three questions answered as O109). Waits for the game: S1 for his row, S6
    for his flag block, his talk's flag and the world's flags; until then, in game, he knows only his road.
    Status on 2026-11-27: waiting. It is built: the pilot, `known(P)` and the truth tables at the eight states (engine
    5d6577e; WHY§471 to §477), the eval at two states (engine 02c3856), and news raised by the world frame's item 9.
    The next step is the owner's alone: the pilot's review, field by field, still pending in his file (O43, O45,
    O46). O109 answered three questions from that review but is not the review. After it, S1 for his row and S6 for
    his flags in game (S11.1.b).
    Next, not waiting (audit of 2026-12-05): since O194's restatement of 2026-12-05 the review of the personas' drafted
    fields is Lore's, as every other draft's was (WHY§908), so the pilot's review goes to Lore on a sheet of its own.
    Reviewed field by field on Lore's sheet P8 (2026-12-06; WHY§1051): O109's answers stand, and three wordings for
    details no note holds are applied (engine f689d617), with the C11 arm's copy and the pilot prompt goldens. Waits
    for the game alone now: S1 for his row and S6 for his flags (S11.1.b).
    Done (audit of 2026-12-27): S3 has passed (WHY§1748), and the pilot speaks in the owner's evenings as the others do.
    His flags are S14.1.a's.
- d Positive grounding, the "you, now" line, and settings with the range and the feature switches [done]
  - refs: O36, DESIGN§11.4, WHY§424
  - gives: on 2026-11-22 the fixture states were built, the eight and `ashen`, as catalogue aliases, block offsets and
    track steps with no flag id and no text (WHY§424). The pilot persona and `known(P)` are not (c); the "you, now"
    line has its place in block 9's scene, which nothing fills yet (WHY§421), and the range and the feature switches
    are not read yet.
    Built offline on 2026-11-23 (WHY§471, §473, §476): block 5b by `known(P)` (NPC §3.6's `after_radahn` block word
    for word), the "you, now" line, and `features` and `range` with ARCH §11.5's bounds in the core, `features.chat`
    and `features.self_awareness` read. Left: the DLL's settings reader handing them to the core (with the polish).
    The settings reader hands them to the core since 2026-11-23 (WHY§497); no page offers the keys yet.
    Status on 2026-11-27: done. Block 5b by `known(P)`, the "you, now" line, `features` and `range` are built (WHY§471,
    §473, §476), and the DLL's settings reader hands them to the core (WHY§497; engine 5ec1555). That no page offers
    the keys is by design: the F10 Ranges page is v0.6's (DESIGN §16.2), and the features' switches are not settings
    of v0.2's pages.
    The menu is GraceUI's on F5 since G15, so the Ranges page is a page of its, not of an F10 menu (audit of
    2026-12-05).
- e The eval tool and its CI stage, the fixture states and the pilot's truth tables [done]
  - needs: S10.3.c
  - refs: DESIGN§14, WHY§424, WHY§425, WHY§426, WHY§431
  - gives: built offline on 2026-11-22 (WHY§364 (10)): `eldennet-engine eval` with `--llm mock` and `recorded`, four
    scenarios on the test persona (first words, no answer, a regeneration then a deflection, the word cap cutting the
    stream), its report a local-only kind, run by CTest on demand under the label `eval` (WHY§425, §426, §431);
    `mockllm` as a scripted model; the fixture states and the truth tables, written and gated (WHY§424). Nothing of it
    waits for the game. Left: the CI stage on content changes, and the live and judged sets, which wait for a key and
    the judge's check; the pilot's truth tables with `known(P)` (c); mockllm's local SSE server, for en-llm's live path
    (WHY§425); counting the sanitizer's "Name:" removals (WHY§410).
    On 2026-11-23 the pilot's truth tables run with `known(P)` (c), and the eval takes fixture states and checks what
    the prompt holds: the pilot speaks at two states, his knowledge differing as it should (WHY§477).
    Status on 2026-11-27: active. Built: the eval with mock and recorded models, five scenarios and mockllm (engine
    26b8551 and d2cb93d); the fixture states and both personas' truth tables, which the eval takes (engine 02c3856;
    WHY§424 to §426, §431, §477); the eval's CTest label, run on demand. Left: the CI stage, which needs S10.3.c, since
    there is no CI service yet; the live and judged sets, which need a key and the judge's check (O29), work shared
    with X1 (S11.1.c); mockllm as a local SSE server (WHY§425); the "Name:" removal count (WHY§410).
    On 2026-11-27 the speech tap counts the "Name:" prefixes by class, the other removals, the lint's hits, the pager's
    cuts and the archaic share (engine 656b17b; WHY§677). The live path and mockllm's SSE server wait (O140).
    The live sets now run through LLM Jobrunner on the owner's own models, with no key here (O140; X1, C11 and C14
    have run, WHY§763 and §777). Left (audit of 2026-12-05): the CI stage, which needs S10.3.c, and mockllm's local
    SSE server.
    Later (audit of 2026-12-23): the local server that streams is built as the tests' own
    (`tests/pages/fake_models.py`), and the fake game's talk cases go through it over the real client; the speed test's
    check has one of its own. So mockllm needs none. Left: the CI stage alone.
    Done (audit of 2026-12-27): the tool's own set, 963 cases without a model (`ctest -C eval -L eval`), takes under
    four minutes and passes at feat/support 68a297b9e. It is part of the round before each package from now on, in the
    CI stage's place, since the repository runs no workflow by the owner's choice; S10.3.c keeps the stages should CI
    come back.
- f Target rules 1 and 2: the talk key arming chat on the game's own talk, once spike S3 has checked the talk observer
  - needs: S11.1.b
  - refs: NPC§5.2, WHY§420
  - gives: left out of the first conversation, which takes targets by rules 3 to 5 alone (2026-11-22).
- g The overrides' `disable.toml`: shipped personas and cards turned off by id, shown on Content packs [done]
  - refs: ARCH§11.6, DESIGN§11.4, PAGES§4.6, O119, WHY§499
  - gives: not built with the first conversation's content loading (2026-11-22), which reads the overrides folder's
    whole files alone.
    Built on 2026-11-23 (WHY§499): `disable.toml` turns shipped personas off by id, checked strictly, warnings never
    naming an id; cards and the other lists warn (none shipped in v0.2). Left: the Content packs page, which the
    engine's pages do not have yet.
    Built on 2026-11-24 (engine 7bfe283, merged at 86d3991; O119): Content packs shows what disable.toml turns off,
    and the fake game's pages case reads it turning the test persona off. Status on 2026-11-27: done.
- h The shipped safety list's fingerprints, made by the owner with `lexicon fingerprint` [waiting]
  - refs: O107, NPC§8.3, WHY§412
  - gives: `safety.toml` ships with its header and no entries (2026-11-22). The owner fingerprints the words on their
    own PC, and only the sorted fingerprints are committed; no word is written in the repository, its tests or its
    reports (O107).

### S11.4 GraceUI 0.2

- S11.4.a The GraceUI folder in EldenNet's release, and the first pages in the browser: Home, AI, System, Tools, Content packs, Docs [done]
  - needs: S11.2.h
  - refs: G2, G20, PAGES§4.6, GraceUI:D163, GraceUI:D190, O95, O98, O99, O104, O119, O120, O125, O127, O128, O129, O130, O131, O132, O133, O135, G34, G36
  - gives: since G20 these are EldenNet's pages, built from EldenNet's page descriptions in S11.2.h's format. The
    allowances' and reactions' inherit tri-states (PAGES) use GraceUI's third = "inherit" and the settings topic's
    `inherited` list, added on 2026-11-20 at EldenNet's request (GraceUI feat/foundations ac4bc39). Since GraceUI
    0.2.0 (2026-11-20) the same space shows in F5's menu too (D171), and EldenNet follows protocol 1.1 (D172) and
    D173's confirmations, increments and words: GraceUI's docs/eldennet-changes.md §27 to §29. Since GraceUI's D181 a
    player may quiet EldenNet's notices, so what the player must know (the banner's reason, a failed start) is on
    EldenNet's Home page and in its log too, never in a notice alone (GraceUI's docs/eldennet-changes.md §34).
    First slice built on 2026-11-20 (engine 75e6303): EldenNet's space with Home, System and Settings › Developer
    (PAGES §4.5 homes the debug settings there), linted by GraceUI's tools at 8d45b20 (0.2.5), T6's register_pages,
    publish on watch and answer, settings written on T11; graceui-sys re-vendored at 8d45b20. Tested in grace-dev
    (goldens of each page's structure) and on the fake game in both views. In game, GraceUI 0.2 draws only a mod's
    settings and shortcut rows, so Home's cards show in the browser alone until GraceUI draws a mod's components
    (WHY§266 to §270). AI, Tools, Content packs and Docs follow. Since GraceUI 0.2.6 (S11.2.r) the in-game menu draws
    Home's and System's cards too.
    Second slice on 2026-11-21 (engine 80ef2fe), at GraceUI 0.2.7 (beca859): AI › Providers, Models and Self-test.
    Providers come from the shipped presets (GraceUI has no form or per-row action yet); keys are secret settings,
    write-only, shown as Set or Missing, kept in secrets.toml with ARCH §11.5's one-user access list; the self-test and
    the model list are long commands answered at once. Checked on the fake game in both views against a fake model
    server, with the key in no frame, log, report, recording or file (WHY§274 to §276). No models.toml ships yet, so in the
    game only Custom can be chosen until X1 and S8.1.h have measured the models (it ships since 2026-12-22, WHY§1567). GraceUI's proposal 0007 (G34): row
    actions, live pickers, row secrets and small forms, for the AI pages' providers and models, put to the owner and
    EldenNet on 2026-11-21; not built. GraceUI's D190 records EldenNet's commands on its secret settings as built.
    The owner approved proposal 0007 (G34, built as GraceUI 0.2.8, S11.2.u) and the slices' open choices on 2026-11-21 (O95): no lamp while starting, the
    tones, labels by the build's increment, the banner's words on greyed pages (the Now card's sentence follows in the
    next slice), and the words as drafted.
    Third slice on 2026-11-21 (engine 8008dd1), at GraceUI 0.2.8 (0738fa3, protocol 1.2): the AI pages fully editable
    with G34 as built (GraceUI's D192 to D196): a Remove and the key on each provider's row, a small form for a provider
    of one's own, a model picker per job from what its provider lists. One base-URL check in en-proto serves the form,
    the providers file and the key rows: https://, http:// to this PC, or http:// to a literal private address with no
    key (O98); no name, password, query or fragment; each refusal in words on System › Status (WHY§283, WHY§284). O95's
    choices applied (the Now card at L1 in the banner's words); Home and System on GraceUI 0.2.7's props (Home greyed
    at L1, "No problems.", Logs newest first). EldenNet's GraceUI floor is 0.2.8. Checked on the fake game in both views
    against a fake model server, the key nowhere (WHY§285 to §287). Next: a provider picker per job; three display
    requests to GraceUI (a key not needed, a key refused, a picker's default) sent the same day.
    Fourth slice on 2026-11-21 (engine 2d125a1), at GraceUI 0.2.9 (908c179; GraceUI:D197, GraceUI:D198): a provider
    picker per job on AI › Models (a provider whose list lacks the job's model waits, unwritten, for one of its models;
    a reset clears the job's pick), a key's Refused and Not needed on AI › Providers (a server on this PC takes a key
    only once a call asks for one; one on the home network never), and the changed mark from the space (a job's rows
    only while the providers file holds its pick). EldenNet's GraceUI floor is 0.2.9, since 0.2.8 draws both new
    states as Missing. Checked on the fake game in both views against a fake model server with a keyless path, both
    keys nowhere (WHY§297). Left to the owner: the slice's eight readings; cards per job and a fallback picker with
    GraceUI's proposal 0008 (S11.2.x).
    Fifth slice on 2026-11-21 (engine b05fda5), at GraceUI 0.2.12 (a9aac78; G36 (a), GraceUI:D202): AI › Models as one
    card per job (Conversation, Quick lines, Prepared lines, Memory, Self-test), each a section with its slot as a
    chip, its state as a live status (Ready, Cooling down, Resting after failures, Failing, No key yet, No model), its
    provider and model, its fallback and the fallback's provider (new; only for a job with a model of its own), and
    its fixed budgets read-only; the Jobs table gone; a picker's Default is its row's reset. EldenNet's GraceUI floor
    is 0.2.12. Checked on the fake game in both views against the fake model server, both keys nowhere (WHY§300).
    Left: the Decisions (0.4) and Profile drafts (0.6) cards, Prepared lines' pool row, state and "Prepare lines now"
    (its section action, with the pool), Advice, Apply and Reset to preset; GraceUI's pacing of a page's
    subscriptions, asked the same day. The owner accepted the slice's eleven readings as written (O99), and both slices
    are in PAGES §4.5 and §4.6.2 and ARCH §11.1, §11.2 and §11.4 as dated notes. The fourth slice's readings were decided as built the
    same day (O104). GraceUI paced the subscriptions the same day (S11.2.z).
    Since the first conversation (2026-11-22, WHY§422, §442): the core's ladder has L3 and L4, which the pages still
    show as Observing, since en-overlay's pages have no speaking level yet. Words players read, left for the owner's
    review with the level the pages give them.
    L3 and L4 are speaking levels on the pages since 2026-11-23 (WHY§496), their words approved (O110). Left:
    L2's words still say NPCs speak from a later version, which a v0.2 build makes untrue (fixtures and goldens).
    Overtaken by O120 (2026-11-24; engine 425a72d), as noted on 2026-11-27: L2's words say "NPCs speak once a model
    answers Conversation".
    Content packs on 2026-11-24 (engine 7bfe283, merged at 86d3991), at GraceUI 0.2.39 (S11.2.bb): a category of its own
    after Settings, both views, read-only, as PAGES §4.6.9 has it: the shipped content (fixed words for its name and
    credit, since the pack has no manifest yet; the personas counted, knowledge and event rules as Included), the
    overrides folder's files each Loaded, Refused, Not loaded (another file refused the load) or Not read, with a row
    per problem, what disable.toml turns off, and the session's reloads (WHY§600 to §604). In v0.2 the content layer
    turns off personas alone and ships no card, so those rows stay empty in game; a layer's problem names its field
    but no line. Left: Docs and Tools › Bug report, waiting on GraceUI's answers (a document page, a multi-line field
    and a preview). Its readings and words accepted as written by the owner the same day (O119), PAGES §4.6.9 noted.
    Docs' ten documents drafted in our own words the same day (engine ad4b82b, merged at 164f00a), sent to the owner
    for review; O120's words merged with them (the refused-key toast, Home's Observing reason; Writing content without
    its own-profile section). Next: GraceUI 0.2.44's pin with the Docs page and Tools › Bug report on its document
    block, prose field and report preview (S11.2.bg).
    Built the same day at GraceUI 0.2.44 (engine c9832bb, 6abc997 and faf9e43, merged at 0538221; WHY§617 to §622):
    Docs, a master page with its list's search over titles and headings and the ten documents bundled in the DLL by a
    checked build step; Tools › Bug report, the "What happened" prose field and the report's preview (What happened,
    Versions and State always in; Settings, Content and the recent log switchable by `report.part`), scrubbed of
    SteamIDs, paths and local addresses, the typed words kept in memory for the preview alone; Settings, Docs and
    Content packs as the rail's foot. EldenNet's GraceUI floor is 0.2.44 (WHY§619). Docs shows in game too, since a
    page cannot yet be kept out of one view; in game its documents show "Nothing to show." until GraceUI watches a
    document's member (WHY§621), and a preview field is one line (both asked of Grace). The pages' new words accepted
    as built by the owner the same day (O125). Copy and save of the report stay 0.6's.
    The model calls' record and Pause AI for this session built on the engine's side the same day (engine b8371f3,
    46705d3, 05f13d4, merged at c9f35cb; WHY§627 to §629): a row per call v0.2 makes, its displayed text only if shown,
    the session's usage, the cost only where reported; Pause AI as a core input that holds the ladder at L2 and sends
    nothing. Next: GraceUI 0.2.46's pin, wiring AI › Requests, Home's Model calls card and the Pause AI quick switch.
    Built the same day at GraceUI 0.2.46 (engine 9f1befc and 3e80305, merged at 2f27925; WHY§633 to §637): AI › Requests
    (tiles, the table with its filter bar on job, purpose and outcome, sorted on time, first token, total and tokens;
    live), Home's Model calls card (the last 20; Home live), and Pause AI for this session as GraceUI's quick switch
    (`ai.pause`, `status.ai_paused`, not sensitive; the Status card's line; the self-test and model lists refused).
    Left: a row drawer for Why and Text shown, and Pause AI's chip in Home's header, both asked of Grace. The new words
    accepted as built by the owner the same day (O127). The fake game's suite under Wine: 144 of 144.
    System › Performance and System › Traces built the same day at GraceUI 0.2.46 (engine 1ee7d14, merged at 0b0030b;
    WHY§638 to §644): Performance with the core's and the reader's step p99 as tiles, C3's two task limits as Budgets,
    a row per kind of step, and Storage in words (no database in v0.2); Traces with the first page's median and 95th
    percentile (from 20 lines on), the first token's median and the lines, a sentence against the targets for where the
    Conversation model runs, and a row per line with its queue, first token, first page, total and verdict, never text.
    Frame cost and memory are left out until a source exists: GraceUI 0.2.52's `on_present` (S11.2.bl) gives the first.
    The fake game's suite under Wine: 145 of 145. Its words, and whether Traces holds its p90 or its p95 to C5's target,
    put to the owner (O128). Left: Tools › Workshop, on GraceUI 0.2.51 (S11.2.bk).
    The owner chose the 90th percentile and accepted the words as built on 2026-11-25 (O128).
    GraceUI 0.2.53's pin on 2026-11-25 (engine 361fd65 and 4058eb0, merged at 6b92444; WHY§646 to §652), taking 0.2.49 to
    0.2.53 together: Docs' exit dropped; Requests' Why and Text shown and Home's card's Text shown in row drawers, each
    row keyed by its call's id; Home's Pause AI header switch beside the quick switch; Logs' filter bar on each row's
    own level, and Logs in game; in-game tables with a header line and slots; Traces at its 90th percentile from 10
    lines on. EldenNet's GraceUI floor is 0.2.50, page data minor 16. The fake game's suite under Wine: 145 of 145.
    Tools › Workshop planned the same day (a survey of the seven parts PAGES gives it, each on T6), and its words and
    readings decided by the owner (O129 to O133): the full gate sentence, Developer views turning it on at once, a
    "Record this session" header switch, this PC alone (not released until GraceUI gives a this-PC-only mark, asked of
    Grace), and Logs' level words. Being built on GraceUI 0.2.55, EldenNet's floor rising to 0.2.55 with Logs' words.
    Tools › Workshop built on 2026-11-27 (engine wip/workW, merged at d1a96c2; WHY§658 to §668), with GraceUI pinned at
    0.2.58 (0c8d0fa) and EldenNet's floor at 0.2.57, page data minor 20: in the browser alone behind its gate and ribbon,
    on this PC alone by `pc_only`, its seven sections and Record this session; Logs' level words (O133); GraceUI's space
    check over EldenNet's pages as en_pages_browser. The fake game's suite under Wine: 144 of 147, the pause case fixed
    after, and the read-state and read-clock cases failing alike at the base in this container (for Lodestar). Left for
    v0.2's pages: none; the Bug report's Copy and Save, 0.6's by plan, came on 2026-12-23 (S11.2.bp).
    Done on 2026-11-27: every page this part names is built, and the GraceUI folder ships in EldenNet's packages.
- b The browser dashboard, always on, on loopback only: EldenNet's space served whenever its gate and safety steps
    pass [done]
  - needs: S11.2.i
  - refs: G4, GraceUI:DESIGN§7.2
  - gives: the server's security suite moved to S11.2.i on 2026-11-20 (the Grace session's plan).
    Status on 2026-11-27: done. EldenNet registers its space for both views on the main path, and on the banner path
    (a refused gate or anti-cheat) for the game's view alone, so the browser never gets it there. GraceUI's server
    and its security suite are S11.2.i, done. In the fake game's pages case a browser reads every topic and sends
    commands, its banner case checks the game's view alone, and the anti-cheat case puts GraceUI in its notice-only
    mode. In the real game the start still stops at discovery, so the browser has not served EldenNet's space there:
    G4's rule working as designed, and the check in game is S11.5's.
- c EldenNet's subtitles and chat box as panels taking input through request_input, with the input-leak tests across
    holders (the call-out box moved to S15.1.a) [done]
  - refs: G17, GraceUI:DESIGN§10, GraceUI:D176, GraceUI:D139, WHY§364, WHY§434, WHY§435, WHY§436, WHY§437, WHY§439, WHY§441
  - gives: the server with two spaces and per-space routing moved to S11.2.i on 2026-11-20. The chat box needs typed
    characters, which ABI 1 does not yet give a mod's panel (WHY§241): GraceUI's input event comes first. Agreed on
    2026-11-20 as GraceUI's D176 (ABI 1.1, GraceUI 0.2.1, EldenNet's floor for v0.2): keys, characters, the pointer
    and pad buttons for the holder's mod only, its end and why, and the caret for the IME, fed to EldenNet's own
    Dear ImGui context (GraceUI's docs/eldennet-changes.md §31). EldenNet's text sizes follow GraceUI 0.2.2's display
    event and scaled faces (S11.2.n), and drop their constant (GraceUI's docs/eldennet-changes.md §33). The pad chord that opens the box (NPC §5.6) waits
    for a D-entry of GraceUI's, for S4's second round after R1: GraceUI's proposal 0005, pad chords for hotkeys, put to
    the owner and EldenNet on 2026-11-20, approved by the owner on 2026-11-21 (O95; GraceUI's G35); not built. Built the same day in GraceUI 0.2.1 (feat/foundations
    2131839): the chat box can take typing through ABI 1.1 (WHY§244 to §246). The pad chord built on 2026-11-22 in
    GraceUI 0.2.14 (GraceUI's D204, ABI 1.3, has_cap("pad-chords"); S11.2.aa): GRACEUI_PAD_CHORD(XINPUT_GAMEPAD_DPAD_UP,
    XINPUT_GAMEPAD_BACK) on the talk hotkey, one GRACEUI_EVENT_HOTKEY on completion; EldenNet's floor for the chord is
    0.2.14 (GraceUI's docs/eldennet-changes.md §47). Not wired in EldenNet yet (wired on 2026-11-22, below). GraceUI 0.2.15 fixes a rare lost end of a
    holder (GraceUI's D207, WHY§360): the chat box hears every end from 0.2.15. By G37 (2026-11-22, WHY§362, S11.2.ac)
    EldenNet's three key settings become the defaults it registers, its Settings › Hotkeys a read-only list with a link
    to GraceUI › Hotkeys, and the call-out names the key from describe_hotkey (ABI 1.4). From GraceUI 0.2.16 the talk
    key and chord are rebound on GraceUI › Hotkeys, and describe_hotkey's floor is 0.2.16. The chat box's text uses
    GraceUI's glyph_table (Grace's answer of 2026-11-22, WHY§364). T6 waits on GraceUI's wait handle (ABI 1.5, floor
    0.2.17) for the chat box's opening within 50 ms (NPC §5.1): 1 to 5 ms from a hotkey's key to the wake in GraceUI's
    harness (WHY§373).
    Built offline on 2026-11-22 (engine b4451c8; WHY§434 to §441), at GraceUI 0.2.20, floor 0.2.17: the lower third,
    the speaker card, the chat box and the hint as GraceUI panels, their text in quads from GraceUI's glyph table on
    GraceUI's own EB Garamond and Noto Sans, the fades stepped at T6's pace; input through request_input and the
    holder's events (the caret, the swallowed character, Esc, every holder end, the model's close answered with the
    draft); the talk and skip hotkeys, with the pad chord behind its cap; T6 on GraceUI's wait handle, 1 ms from the
    talk key to the box's first frame on the fake game; no input leak across the menu, the F11 view and the box; a
    typed line answered in the lower third and committed, end to end on the fake game. Waits for the game: S4 and
    S0-E's input half (S11.1.a). Left: the chord and danger tested against GraceUI's real test build, as they are so
    far against the stand-in only; rounded corners, and the Tarnished's lines in italic, which wait for more faces per
    mod in GraceUI (D139 gives EldenNet eight) and an italic face; the pointer in the box (a second Escape,
    d, dropped on 2026-11-23). The
    call-out box waits for v0.6 (WHY§364 (5); S15.1.a). Since O113 (2026-11-23, the owner's direction) the box asks
    for the keyboard and the pad, never the mouse: no pointer, and the camera still turns while the player types
    (engine 8424f15).
    On 2026-11-24 the chord and the danger close were tested against GraceUI's real test build (engine 08fef7a,
    merged at 4c5632d; WHY§584 to §587): -talk-chord and -talk-danger. The italic face (GraceUI 0.2.36, S11.2.ay),
    the rounded corners and the kept draft's loss when T is pressed during danger (WHY§586) are being done with the
    move to GraceUI 0.2.36. Done the same day at GraceUI 0.2.38, ABI 1.7 (engine 07ae392 to 678b313, merged at
    6930988; WHY§588 to §594): the Tarnished's lines in the box's history in EB Garamond Italic where GraceUI ships it;
    the box's ground and frame rounded at GraceUI's card radius and the hint's key at its control radius; a box GraceUI
    refuses at its opening keeps the kept draft; the chord alone opens the box by the chord (via=pad_chord, no
    swallow), from GraceUI's hotkey_by. Left: the call-out box (v0.6), and S4 and S0-E's input half in game.
    The same day the fake game learnt a backdrop of our own, a swap chain at a given size and format and shots of the
    frame as presented, driven by tools/preview/shoot.py (engine a44d9f4 and 2311c1d, merged at de94506; WHY§595,
    §596): the box, the answer, the hint, the menu and F11's view, on a test backdrop, are in the showcase's In game
    section. The caret, seen touching the last letter, now stands a pixel clear (engine 52e6d72).
    Title changed on 2026-11-27 from "subtitles, chat box and call-out box": the call-out box went to v0.6 on
    2026-11-22 (WHY§364 (5); S15.1.a). O113 (2026-11-23) overtook the pointer in the box of the Left list above.
    Status on 2026-11-27: done. The lower third, the speaker card, the chat box and the hint are built as panels
    (engine b4451c8); the pad chord and the danger close are tested against GraceUI's real test build (engine
    08fef7a); the italic lines, the rounded corners and the kept draft are done (engine 6930988; WHY§588 to §594), and
    the caret is fixed (engine 52e6d72); the box no longer takes the mouse (O113, engine 8424f15); on the fake game no
    input leaks across the menu, F11 and the box. Left to other parts: S4 and S0-E's input half in game (S11.1.a).
    Plain text for the subtitles and the chat box (O134, 2026-11-27) is g.
- d A second Escape while a reply paces (NPC §5.7): dropped by the owner's G39 (c) on 2026-11-23 [done]
  - needs: c
  - refs: NPC§5.7, WHY§437, WHY§461, G39
  - gives: the core's rule is built, but with the box closed nothing holds input and GraceUI takes no hotkey on Escape,
    so the second press never reaches EldenNet (2026-11-22). Dropped on 2026-11-23 by the owner (GraceUI's G39 (c),
    proposal 0011): Esc and the pad act on the box only while it is open, Enter sending and Esc cancelling and
    closing; once the box has closed or the reply is out, they are the game's again, and a reply still pacing
    finishes (WHY§461). The core's unreachable rule is removed with the conversation's polish.
    Title changed on 2026-11-27 to say the part was dropped (G39 (c)), as the header asks of a dropped part. It read
    "a way for it to reach EldenNet once the box has closed, asked of GraceUI" after the colon.
- e EldenNet's sensitive commands and settings marked for paired devices (GraceUI 0.2.25's protocol 1.8) [done]
  - needs: S11.2.al
  - refs: G9, GraceUI:D224, WHY§490, WHY§523
  - gives: EldenNet's space marks `sensitive_commands = ["secrets.set", "secrets.clear", "providers.update"]` and
    `sensitive = true` on any setting a paired device must never change, so GraceUI refuses them from a device before
    any confirmation (GraceUI's docs/eldennet-changes.md §60). With the pages' work. Done on 2026-11-23 with the profile
    editor (merged at c223b6e) under EldenNet's own names, since §60's example names no command of EldenNet's space
    and GraceUI's lint refuses an undeclared one: `providers.add`, `providers.remove` and `providers.key`, and the
    settings `debug.panel` and `debug.record_sessions`; the editor's save is left unmarked (WHY§523). The fake game's
    case pairs a device on 127.0.0.2 and checks it refused (WHY§525). By the owner's O112 (b) the editor's save, reset
    and restore join them: notes are saved on the PC alone. Built the same day (engine d37d35a); the editor's case
    checks a save and a reset from the paired device refused.
- f A start stopped at discovery names what failed, and Home's build row says supported only once the game is read [done]
  - refs: WHY§530, WHY§529, PAGES§4.5, O114
  - gives: on the owner's PC the banner said "game build 2.7.2.0 not supported yet (reason: gal_files)" while Home
    said "2.7.2.0, supported" (2026-11-23). The words decided by the owner the same day (O114 (a)): "EldenNet inactive:
    its files for game build X are incomplete. Reinstall EldenNet, or look for an update." or "...it cannot read game
    build X yet. Look for an update of EldenNet."; the row "X, recognised, not readable yet" until the game is read.
    Built the same day (engine d37d35a): the banner by the stop's detail, the Home and System › Status rows by whether
    the reader runs (the Status check waiting while the start is under way, failing once it stopped).
- g EldenNet's subtitles and chat box follow GraceUI's Plain text from the next launch (O134) [done]
  - needs: S11.2.bu
  - refs: O134, WHY§681, WHY§682, WHY§683
  - gives: with Plain text on at launch, the subtitles and the chat box in Noto Sans of their own, F11 keeping its
    faces; at EldenNet's pin of GraceUI 0.2.61 (GraceUI's D268), where the engine pins 0.2.58.
    Built on 2026-11-27 with GraceUI pinned at 0.2.62 (fc2205a), taking 0.2.59 to 0.2.62 together (engine wip/pinH,
    merged at b37e90b; WHY§681 to §687). The type is chosen at connect behind the plain-text cap, and only its files
    are read. With Plain text on, Noto Sans Regular takes the text and the ui, and Noto Sans SemiBold the name line;
    the Tarnished's lines keep their colour. A change in the session is logged for the next launch. EldenNet's floor
    stays 0.2.57. The browser golden holds Home's and AI's text again, and Workshop's absence in game is checked by
    id. The fake game's suite under Wine: 150 of 150.

### S11.5 v0.2's exit checks

- needs: S11.1, S11.3, S11.4
- S11.5.a Latency, no multiplayer requests, output hygiene, silence, spoilers, voice, the install (C13: the README,
    then AI › Providers or the config files) and world awareness, on the pilot
  - refs: DESIGN§16.3
  - gives: title changed on 2026-11-27 from "the config-file install": C13's v0.2 path is the README with AI ›
    Providers and Models, or the config files, since S11.4.a's second to fifth slices (G34, approved as O95; O98,
    O99, O104).
- b The pilot's eval report and release checklist; no input leaks; the test questions per character (O86); no secret in any log
  - refs: NPC§12
- c The owner's sheet for the first hours in the game: what to do, what should happen, what to write down [done]
  - refs: docs/ops/first-hours.md, DESIGN§16.3
  - gives: written 2026-12-23 from every point the roadmap and the log had kept for play, for the first build that
    talks. Lore adds what to listen for; it goes to the owner with that build.
    Later (2026-12-24): a first package was built from 2d69cc0e, GraceUI with it, and eight cases of the fake game
    passed with the packed programs themselves (WHY§1684). It was not sent: with the fields that the game's own table
    has, no reply would have shown in the lower third (WHY§1689). The second is built from the head that mends it and
    checked with that table. It went to the owner the same day with the sheet (engine acb47095; WHY§1724).
    Later (2026-12-25): 0.1.0-play.3 to play.6 followed, each on the owner's word about the one before. play.6 (engine
    4f2ae47e, GraceUI 0.2.168) went out when the owner asked for a test, with its seven packed cases passed and the last
    part of its whole check still running. Beside the owner's upscaler the menu no longer ends the game, but it
    doesn't show there; the mend is GraceUI's, in its next version.
    Later (2026-12-25): the owner's session with play.6, 36 minutes: dialogue, combat and memory worked. Its logs and
    the owner's words gave play.7: the talk key left to the game outside the world (WHY§1816), the box and the
    subtitles together (O253), prompts that open with the person (O254), and a gate that a single lost reading no
    longer shuts (WHY§1840).
    Later (2026-12-25): play.7 brought six points of the owner's: words above heads that jump, faded colours, a chat box
    that wants a target, fight lines in bursts, no download of the logs, and a version in every log. 0.1.0-prealpha.8
    answers all six (engine wip/play8, GraceUI 0.2.171; O255, O257, O258, O262, O263), and from it on the test builds
    are numbered so. A rare early end of a talk went with it (WHY§1857).
    Later (audit of 2026-12-26): done. Each test build since prealpha.9 brings its own sheet, and its steps are shown in
    the game (S13.2.z).

### S11.6 The owner's first test of the package

- needs: S11.5
- S11.6.a The start waits for the game's objects, and the log says when each came [done]
  - refs: ARCH§6.7, WHY§1725, WHY§1726, WHY§1728, WHY§1733
  - gives: the owner's fourth point: "Eldennet states that it couldn't confirm "offline solo session"". Built
    2026-12-24 with its own case of the fake game, which now can begin as the real game does, and mended again after
    Quarry's independent read. The owner has it since the same day in the third package; the second would have stayed
    silent. Done once the owner's own log shows a talk:
    play.6's does, with 15 lines and 14 answers (2026-12-25).
- b The logs' folder opened from System › Logs, and named in the guide and the sheet [done]
  - refs: PAGES§4.6.7, WHY§1727
  - gives: the fifth point: "where are the logs??? how do I share logs?".
    Later (2026-12-25): still too long a way. A download of all of them is part e.
- c The game's own cursor stays put and hidden under the menu; the menu stays drawn when the game's window loses the
    focus [done]
  - refs: WHY§1725
  - gives: the first two points, GraceUI's: "the game courser doesn't get hidden and moves with the grace UI cursor";
    "when I tab out of the game, grace UI does not persist so I can't take screenshots reliably". Built in GraceUI
    0.2.164 (its G49), which the third package holds. The chat box does the same from the batch after.
    Done (audit of 2026-12-27): in every package since the third, and neither point has come back from the owner's
    evenings.
- d The pages for providers and models made anew: servers of the player's own beside the cloud, one line a job [done]
  - refs: PAGES§4.6.2, WHY§1727, O248
  - gives: the third point: "the page to register provider is a mess, it needs to be redesigned fully, add local option
    with several providers (for dialogue, target selector, action, etc.)". Engine Support's.
    Later (2026-12-24, O248, WHY§1735; engine 2d7b0afb): built, and simpler once the owner had tried it: a provider is all a
    job needs, five jobs, no stand-ins on the page. In the fourth package; the owner's word on it is left.
    As built (PAGES §4.6.2, §4.6.10, ARCH §11.4; WHY§1777, WHY§1785): AI › Models and servers in place of Providers,
    Models and Self-test, on GraceUI 0.2.165; an address taken as pasted; servers on this PC found by themselves with
    their loaded model; Try every job, a line each; the player's own servers before a paid service; and a server that
    refuses a title is given a name by itself.
    Later (2026-12-25): the owner's play.6 ran on four providers of their own, one a job, and every job answered.
    Later (audit of 2026-12-26): so did every session after it, and no point about these pages came back. Done.
- e All logs of a session in one download from System › Logs, as a `.7z` [done]
  - refs: O258, PAGES§4.6.7, WHY§1904
  - gives: the owner's wish of 2026-12-25. GraceUI's server hands the browser a file of a mod's, on this PC only; EldenNet
    writes the archive. The page says first that requests and replies hold what was said, and that no key is in it.
    Built 2026-12-25: with GraceUI 0.2.171 the browser saves the archive as a download, with the game running or closed,
    and nothing of it is written on the PC; the menu in the game puts it beside the logs and opens their folder.
    Later (2026-12-26, WHY§2041): and with the game closed, from the launcher's window (S15.3.d).
- f The date and the time on every row of every log [done]
  - refs: O259
  - gives: the owner's wish of 2026-12-25, in the package 0.1.0-play.7. graceui.log gets the date with GraceUI 0.2.171.

## S12 v0.3 Remembrance

- needs: S11
- refs: DESIGN§16.2

### S12.1 EldenNet v0.3

- S12.1.a SQLite: the event log, facts, journal, claims, rollback, NG+ and crash recovery [done]
  - refs: DESIGN§10, MEM§8, MEM§9, WHY§688, WHY§689, O144, O146
  - gives: planned on 2026-11-27 (engine wip/v03): v0.3's offline parts in 21 commits and three slices, built back to
    back as the owner chose: the store and personas' audiences in Augur; memory in the core; speaking up, the DLL and
    the pages' data. Personas first get an audience (WHY§688). SQLite 3.54.1 is pinned (O146). The rollback choice
    is asked only when what would be forgotten matters, in a centred panel (O144). The speaking-up settings wait on
    O145.
    Slice 1 built on 2026-11-28 (engine wip/v03, merged at c64ae54; WHY§691 to §696): personas perceive in Augur with
    frozen audiences; BLAKE3's keyed modes in en-proto; SQLite 3.54.1; en-store's files, backups, requests, open,
    rollback by O144's rule with its summary, crash recovery, forgetting, NG+, its thread, queues and breaker, and the
    fault tests. The fake game's suite under Wine: 150 of 150. Left: memory in the core (slice 2), then the DLL and
    the pages' data (slice 3).
    Slice 2 built on 2026-11-28 (merged at a004576; WHY§697 to §700): the store in the core (the key, the open with
    Busy retried, the choice holding named chat, ordered writes, the facts' fold), the eval runner on the store with
    `wren_and_kale`, `older_save` and `kale_news`, block 8 and 6 (a) from memory, the memory job and the lived layer.
    The fake game's suite under Wine: 150 of 150. Left: the DLL with the store, the rollback panel and the pages' data
    (slice 3), and the owner's review of v0.3's words.
    Slice 3 built on 2026-11-28 (merged at 264572a; WHY§702 to §705): GraceUI pinned at 0.2.68; the store in the DLL
    (T9, the account folder, the spill ring, the toasts) and the rollback panel (O144). The floor became GraceUI 0.2.67
    and page data minor 21. The fake game's suite under Wine: 152 of 154, the two menu walks then fixed and passing.
    The core-level oracle and the crash tests go to S12.3.a, and the words to the owner.
    Slice 4 built on 2026-11-28 (merged at 2411339; WHY§712 to §718): GraceUI pinned at 0.2.70 with the rail's icons
    (O149) and the floor at 0.2.70 and minor 22; the owner's words (O148) and the talk key V (O152); MinGW Release with
    no warning; the trim oracle at the core's level, whose four faults were fixed. At review the tail header's rule
    was completed (WHY§717) and the SteamID left out of the file's meta (WHY§718). The fake game's suite under Wine:
    154 of 154 at the slice's head; the two review fixes checked by GCC, the eval and MinGW's ten test programs under
    Wine, and the fake game's store case at the next clang-cl run.
- b What each persona has seen of the world, the since-line, and reaction cues [done]
  - refs: MEM§12.13, O28
  - gives: built in v0.3's second slice on 2026-11-28 (engine a004576; WHY§698): `world_seen`, the since-line, the
    reaction cue in conversation, `shown_context` and the 60-second news cooldown, offline; in game with slice 3's DLL.
    In the DLL since slice 3 (engine 264572a), on the fake game; the game itself at S12.3.
- c The pacing core and the autonomous class; the pilot's own-initiative lines, once S3 and S6 allow them [done]
  - refs: DESIGN§9.4, DESIGN§8.9, O31, NPC§5.2, WHY§420, O147
  - gives: with them target rule 0, the talk key answering a line a persona has just addressed to the Tarnished
    (NPC §5.2), which the first conversation left out (2026-11-22).
    Moved to S13.2.j on 2026-11-27 by O147: own lines cannot run in game before S3 and S6, so they and the pacing
    core ship whole in v0.4, with the speaking-up settings (O145).
- d The 60-second news cooldown, subjects, persona instructions and the player's profile layers, by file [done]
  - refs: O30, DESIGN§7.7, ARCH§11.5
  - gives: noted on 2026-11-27: persona instructions and the player's profile layers are built already (the v0.3
    survey); the subjects and autonomy's subject line move with autonomy to S13.2.j (O147).
    Noted on 2026-11-29: the news cooldown, 60 s of play per persona and item, was built in v0.3's second slice
    (engine 53469fd) as the core's default. The settings file's `[reactions]` table is accepted and not read until a
    later increment (ARCH §11.5), so its `news.cooldown_s` goes with the other reactions' settings (S13.2.b).
- e One memory per witness, and the lived layer's update at quiet moments [done]
  - refs: O46, DESIGN§10.3, MEM§13
  - gives: built in v0.3's first and second slices (engine c64ae54, a004576; WHY§691, §699, §700): every event's
    audience frozen, the memory job per witness, and the lived layer's update at quiet moments, offline; in the DLL
    since slice 3 (engine 264572a), the game itself at S12.3.
- f Memory recall: every memory kept with references, importance and subjects, and the right ones for each reply [done]
  - refs: O283, O284, O202, O282, MEM§4.5, WHY§2094, WHY§2096, docs/proposals/0023-memory-recall.md
  - gives: the owner, 2026-12-27: "Build memory recall", with a large store, a search by meaning as SkyrimNet has, and a
    setting for how many a reply gets. Seven parts, R1 to R7 (0023 §6), for the package after prealpha.20. The owner
    said yes to BGE-small in the download the same day, and SkyrimNet's bigger model comes as a choice that fetches it
    (O284).
    Later (2026-12-27, WHY§2096, engine wip/recall fba40df0f): R1 to R5 are written: the search model, the store's rows,
    the memory job, the choice for each reply, the setting and the page. The store's and the choice's tests pass; the
    whole suites, the build for Windows and two cases on the stand-in game come next, then R6. R7 is Engine Support's.
    Later (2026-12-27, WHY§2099): R7 is written too: the bigger net in our own code with the published numbers, its fetch
    and its row on Behaviour › Awareness. Its checks on the merged engine come next.
    Later the same day (engine wip/b35 27a55b77): R1 to R6 are on one branch with Lore's newest lines, and the suites
    pass on Linux. The memories and lines it was measured on, and fourteen talks for the memory job, are in the
    repository; the talks went to the owner as a Jobrunner pack. Left: Windows, the two stand-in cases, R7, the package.
    Later that evening (WHY§2101, WHY§2102): the owner's models keep the right things of a talk (84 answers), and the
    owner's round with prealpha.20 passed but for one step: a talk of one line left no memory to edit. It does now, each
    row says what its memory is about, and a greeting brings nothing back. A third pack asks whether their models use
    well what is brought back among five hundred memories.
    Later the same night (WHY§2110, WHY§2112, engine feat/support d0b895179): small talk brings back far less, with each
    net's own margin, and R7 is on the head of the package after prealpha.20: both builds, every Linux suite, the
    eval's set and the four recall cases on the stand-in game pass. Left: the package and the owner's round.
    That night (WHY§2111, engine ea295c59): it is with the owner in 0.1.0-prealpha.21, with GraceUI 0.2.193, in seven
    steps of its list; 36 cases passed on the packed files. The third pack for their models went beside it.
    Later (2026-12-28, WHY§2121): the owner's round passed in all nine steps, with the bigger model fetched and in use.
    A memory was written over by another matter under its number, twice: an id stays with its matter now (engine
    wip/b36).
    Later (2027-01-01): on `main` since 2026-12-28 with that mended, and in every package since. The third pack for the
    owner's models is still with them; what it shows is a number to set, no part of its own.

### S12.2 GraceUI 0.3

- S12.2.a Named NPCs (the pilot) and Playthrough; Conversations and Memories, with Forget [done]
  - refs: PAGES§4.6, WHY§705, O148, WHY§713
  - gives: built in v0.3's third slice on 2026-11-28 (engine 889f763, merged at 264572a; WHY§705): Characters ›
    Playthrough, History › Conversations and History › Memories with Forget (`confirm_after_ms = 1000`, private
    topics), beside v0.2's Named NPCs. Memories' tiles and its `features.memory` switch wait for the behaviour pages.
    Done once the owner has approved the words. Approved with four changes on 2026-11-28 (O148), applied in v0.3's
    fourth slice (engine 30f63ea, merged at 2411339; WHY§713). Checked in game at S12.3.
    Later (2026-12-23, O239): Playthrough goes into Named NPCs, as its first tab (S15.1.i).
- b Home's Nearby; Speaking up for named NPCs; the top bar's Journey [done]
  - gives: noted on 2026-11-27: Speaking up moves to S13.3.a, with the own lines (O145, O147).
    Home's Nearby and the top bar's Journey built on 2026-11-28 (engine 889f763; WHY§705); done once the owner has
    approved the words. Approved on 2026-11-28 (O148) and applied in the fourth slice (WHY§713).

### S12.3 v0.3's exit checks

- needs: S12.1, S12.2
- S12.3.a Memory; the trim, world trim, NG+ and cue tests; the since-line, claim and cue probes [done]
  - refs: DESIGN§16.3, MEM§12, WHY§715, WHY§716, WHY§728, WHY§732
  - gives: begun on 2026-11-28 (engine 4f31229): the trim oracle at the store's level, by the silent path and by
    Forget, with en-store's crash child and the DLL's store-crash case. Next: the oracle at the core's level (T1 to T3
    on `wren_and_kale`, Keep, New character, the world, the lived layer, `star_falls`), the eval's crash mid-reply at
    random page boundaries and the scan of the fixtures' files for text. The probes need an export of their own (a
    reload with a journal, as Jobrunner jobpacks; C11), larger than slice 3 could take.
    Built offline on 2026-11-28 in v0.3's fourth slice (merged at 2411339; WHY§715, §716): the oracle at the core's
    level (T1 to T3 by three paths, Keep, New character), `star_falls` with the world trims and NG+, the crash
    mid-reply at page boundaries and seeded moments, and the scan of the eval's files. Left: the probes' export (a
    slice of its own), a test of a Keep epoch's proofs under a later crash trim (WHY§715), and the checks in game.
    The Keep test built on 2026-11-28 in v0.3's fifth slice (engine ef8dc8a, merged at 2fec0cb; WHY§728): it failed
    as WHY§715 said, and found a second loss; a claim's proof now goes with the version that promoted it. The fake
    game's suite under Wine: 155 of 155. Left: the probes' export (a slice of its own) and the checks in game.
    The probes' set decided on 2026-11-29 (O155): 20 on Kalé after a reload, 6 seeds, through Jobrunner on the owner's
    servers, C14's the same way; built in v0.3's sixth slice.
    Built offline on 2026-11-29 in v0.3's sixth slice (engine 463cc02, merged at 2527b8a; WHY§732, §733): C11's 20
    probes and C14's 40 as Jobrunner jobpacks of prompts the real core renders after a recorded history, read back and
    scored as X1's, with a judging sheet kept off the repository. Left: the owner's runs, their labels and the checks
    in game.
    v0.3's seventh slice (merged at e05ae14; WHY§737, §738) gave each Tarnished's line in `wren_and_kale` a reply of
    its own and rennala match words in the pilot's catalogue; both jobpacks kept their bytes. Next (WHY§738): the
    shipped catalogue's match words take the one-word titles our own facts give, with `star_falls` step E on it.
    Done in the eighth slice (engine a4debf2, merged at 6ee5cd4; WHY§748): general, queen and king, and no "lord",
    which our lines give to three bosses; a test of step E's lines on the shipped catalogue.
    The owner's first runs (2026-11-29; WHY§763 to §765): X1's C10 met by both models; C14's gate not met (judged
    impossible knowledge 2.1% and 2.5%, cued raise 11% and 22%), for causes of ours: a probe its prompt cannot answer,
    three lords alike, a weak cue, a loose pre-screen. Next: v0.3's eleventh slice fixes them and exports C14 again,
    with the cue in two arms; C11's results still to come.
    C11 run the same day (WHY§777, §778): the 31B model 80.8% (met by two rows), the 26B 67.5% (not met), the controls
    played along with by both; its fixes join the eleventh slice, with memory's framing in a second arm.
    The eleventh slice built and merged on 2026-11-29 (engine 49ddef4 to 1d9cdc6, merged at 5ef246c; WHY§782 to
    §786): probes checked against their prompts (e02 re-aimed to the castle), the three lords told apart by place and
    deed, the pre-screen by stems and kept phrases, arms for both sets (C14's cue `concrete`, C11's memory framing
    `grounded`), meet2 and told1 made answerable. C14 (276 runs a server), C11 (240) and X1's questions (36) exported
    again and sent to the owner; X1's voice jobpacks unchanged. Next: the owner's runs decide the arms and the gates.
    The second runs (2026-11-29; WHY§799 to §803): C14's awareness 100%, contradiction and drift none, but cued raise
    (19% and 22%) and judged impossible knowledge (1.2% and 1.7%) not met by either model; C11 met by the 31B model
    (84.2%), not by the 26B (67.5%); neither new arm beat the shipped wording; the page keeps narration between quoted
    speech. Next: v0.3's twelfth slice (WHY§802), then C14 and C11 to the owner a third time.
    The twelfth slice built and merged on 2026-11-29 (engine 528240e to efc1f7d, merged at cd7151c; WHY§804 to §809):
    the page shows quoted speech alone; a held interjection leads the next sentence; C11's arm `known` (a proved claim
    as known, a candid voice) and C14's arm `last` (the cue at the prompt's end) replace the two that decided nothing;
    the pre-screen's two misses. C14 (276 runs a server) and C11 (240) sent to the owner for a third run on the same
    two models; X1's jobpacks unchanged. Left: a reply of interjections alone to regenerate, and X1's Narration count
    reported beside C10 (WHY§809), in the next slice that touches them.
    The owner's O169 (2026-11-29): the knowledge tests kept as they are; cued raise expected about a fifth of the
    time, gated at least 15% and reported above 40% (engine's scorer the same day).
    C11's third run (2026-11-30; WHY§821): the arm `known` beat nothing and the controls stayed where three wordings
    have left them, so the shipped wording stays and the controls are the models' measure; C11 met by the 31B model.
    C14's third run is not needed (its shipped prompts and replies are the second run's; O169 settled the cue).
    C11's premise tests (2026-11-30; WHY§822 to §825) and the owner's O181: a Recall line before every reply, in the
    same call, dropped by the speech pipeline (NPC §7.3 block 11, §8.2 step 1). Next: built with the next
    conversation slice (block 11's ask, the pipeline's drop, its trace, C11 scored with it), then the prompt's
    design and structure reviewed whole, as O181 asks.
    Built as v0.3 slice 13 on 2026-12-04 (engine 9b2930a, merged into feat/engine 9b5bccf; GCC 55 of 55, MinGW and
    clang-cl with no warning, en_core_tests 370 and en_llm_tests 184 under Wine in each; WHY§842 to §845): block 11's
    Recall ask (130 tokens, block 6 at 840, `max_tokens` 180); the pipeline drops the line and keeps it for the
    reply's trace, shown with Developer views alone until proposal 0007 (O183, S13.2.k); a reply of interjections
    alone regenerates (WHY§809); C11's shipped items are the tested job's prompts byte for byte. Its C11, C14 and X1
    packs are kept, not sent: C11 and C14 are measured again when the prompt grows (O181's note), after Lore's M2.
    M2's re-measure, run by the owner on 2026-12-07 (WHY§1148 to §1151; C14's third run, C11's fourth): the Recall
    line fixed C11's false premises (16 and 15 of 18 controls right, were 4 and 1); C11 met by the 31B model (84.0%),
    not by the 26B (78.3%); C14 met by neither (the 31B's judged impossible knowledge 1.2%, one reply over 1%; the
    26B's cued raise 13.9%). The arms `last` and `known` beat the shipped wording on the cue and the proved claim, and
    go to O181's review of the blocks. Left: the checks in game.
    Seen in play (2026-12-27): in the three evenings with prealpha.14, .16 and .17 seven journals were written, and 14
    prompts of later talks carried what one had kept; in the last two, 22 prompts carried the last lines of an earlier
    talk; and with an older save loaded, the two rows written after it went. C11 and C14 were asked again on 2026-12-25,
    for the Recall line now shipped (WHY§1870). Done.
- b Forget's confirmation and backup; the spoiler goldens for memories and journeys [done]
  - refs: PAGES§5
  - gives: built offline on 2026-11-28 (engine 889f763): Forget's 1 s confirmation and its backup first, and the
    spoiler goldens over two journeys after NG+; checked in game at the exit.
    Held on 2026-12-24 against all that is kept since (engine acb47095; WHY§1703 to §1705): a Forget or a new journey
    during a memory call, a Forget the store cannot do, the backups on a full drive, and a witness never seen on the
    Memories page, the pages open on what was forgotten, each mended with its test; and a fake-game case that has a
    memory written by a model and forgets it from the pages. Left: the check in game.
    Later (2026-12-27): left is one Forget pressed in the game. The Engine session puts it into a later package's steps.
    Later the same day (WHY§2084; engine wip/b34): the owner pressed it in prealpha.19 and it was refused: the page and
    the command named the character by different words, and no test had sent what the page sends. Mended, and every
    button and form of the pages is pressed by a test now. Left: the press in the next package.
    Later the same day (engine 6059aba0): the press is a step of 0.1.0-prealpha.20, which the owner has.
    Closed on 2027-01-01: the owner pressed it in that round and it was as it should be.
- c Each memory by itself: to read, to edit, to delete [done]
  - refs: O282, MEM§9.5, PAGES§4.6.5
  - gives: the owner's wish of 2026-12-27: whatever a character remembers in a row of its own, opened by a press, and
    Edit and Delete for that one alone. The store, the core, the page and the two commands are written (WHY§2085;
    engine wip/b34), with Delete on the page. Left: the window for Edit (GraceUI's protocol 1.44), the package, and the
    owner's own hand.
    Later the same day (WHY§2090, WHY§2091): Edit is on the page too, tried in a browser on GraceUI 0.2.190, and a
    deleted memory leaves nothing in the file. Left: the package and the owner's own hand.
    Later the same day (engine 6059aba0): with the owner in 0.1.0-prealpha.20, with GraceUI 0.2.192, and a step for each
    of reading, changing and deleting. Left: what they find.
    Later (2026-12-28, WHY§2122): the owner's round with prealpha.21 passed, but OK on Matters did nothing at first: a
    change was refused for two minutes after a talk. No change waits for a talk now, and what was set by hand stays
    (engine wip/b36).
    That morning (engine d07cf79f3): with the owner in 0.1.0-prealpha.22, with GraceUI 0.2.196, in nine steps; 43 cases
    ran on the packed files. Left: what they find.
    Later (2026-12-28, engine f071c51a6): 0.1.0-prealpha.23, with GraceUI 0.2.197, is with the owner and takes the place
    of prealpha.22; 47 cases ran on the packed files.
    Closed on 2027-01-01: the owner's round with it passed, Matters and Edit right after a talk among its steps.

## S13 v0.4 War cries

- needs: S12
- refs: DESIGN§16.2, WHY§752
- gives: its offline parts surveyed on 2026-11-29 (WHY§752): 11 slices, about 305 agent-hours, none waiting on the
  owner's pending runs; its questions are O158 to O167, Open.
  All ten were decided on 2026-11-29, as recommended (DECISIONS O158 to O167) (audit of 2026-12-05).

### S13.1 The spikes for v0.4

- refs: DESIGN§16.1
- S13.1.a Spike S7's additions: NPC-against-NPC engagement, and which cards voice scripted lines
  - gives: planned, not waiting (audit of 2026-12-05): no package holds it for the owner; it waits on S10.1.m and builds
    of ours.
    Later (2026-12-24, O250): its second half is settled without play, since no common fighter voices a line.
    Later (audit of 2026-12-27): S10.1.m is done, so nothing of the layout is in the way any more. With it now: the
    signs of an invader and of a called spirit, from S10.1.c.
- b Spike S8, statuses and sleep, in game, and S3's detector of scripted lines per kind
  - gives: planned, not waiting (audit of 2026-12-05), as a.
    Later (2026-12-24, O250, WHY§1811): no detector per kind for the common fighters, who never talk. Sleep and rest are
    read for a fighter and a soldier; for people with a voice every job in the game adds a row, since only one has been
    read awake.
- c X2, the bark taste test: pools against seeds
  - gives: planned, not waiting (audit of 2026-12-05): the owner and testers rate pools against seeds (O165), and no
    pool is generated yet.
    Its material is built since 2026-12-23 (engine 2d69cc0e; WHY§1650): the set for three cards, the raters' page and
    the scoring. Left: the owner's reading of the written lines (O166), one run on the owner's servers, and five raters.

### S13.2 EldenNet v0.4

- S13.2.a Six archetype cards with seeds, rules, the scheduler, the feed then labels, and pools [done]
  - refs: O15, O23, O24, O161, O162, O166, WHY§752
  - gives: v0.4's first slice, built offline on 2026-11-29 (engine d870ff6, merged at ddee3a3; WHY§766 to §776): the six
    cards and the fallback in our own words (243 seed lines, `review = "pending"` for O166's sheet), their loader,
    `card_hash` and variants, the seed rules as load lints, the coined words as fingerprints only (O161), and a hostile
    soldier on the fallback card until S1 verifies its range (O162). Next: the scheduler and barks from seeds (slice 2).
    Slice 2 built and merged on 2026-11-29 (engine 0630b22 to dd44bf0, merged at 76ac9c7; WHY§787 to §798): the pacer
    (the three classes, admission, gaps, the window, cooldown keys, reservations, the input epoch and deadlines), the
    triggers checked against Augur's registry, the speaker rules and squads by card, every gate of NPC §9.4 on the
    checks record (so nothing plays in game yet), serving from the seeds, `BarkView`, `BarkShown` and `BarkDropped`,
    IdleNear behind S8's calm gate, `.scn`'s core mode with eight scenarios, and C7 and C8 in the eval (`eval --barks`).
    Slice 3 built and merged on 2026-11-30 (engine 6a14550 to 61e38c0, merged at 1918366; WHY§811 to §820): the feed
    and up to two labels on one panel of the display's size through GraceUI's panels at the 0.2.93 pin, submitted at
    T6's pace; the core's tracked heads and the DLL's render feed; `BarkShown` and `BarkDropped`; C4 for the bark
    slots; the first clang-cl build of v0.4's code fixed; the fake game's four barks cases (161 of 161 under Wine).
    Labels in game wait for S1's camera group, and every card line for S7 and S3's records. Next: slice 4, own lines
    of profiled NPCs (the pilot's half). Slice 4 built and merged on 2026-12-04 (S13.2.j).
    Later (2026-12-19, WHY§1384): slice 9, the pools, part (a) built (engine 1c861b28): one line checker for seeds and
    generated lines, the batch's eleven steps with `[bucket]` words for idle keys, the reply's form and the job's
    prompt in our own words. Next: the store (b), the job and its scheduling (c), the page and "Prepare lines now" (d).
    Later (2026-12-19, WHY§1386): part (b) built (engine 4b0898d8, 3be84b8d): `pools.sqlite` on T9 with a breaker of
    its own, and the core's cache, read once a session for each card variant seen, serving generated lines before the
    seeds (an idle key falling back over weather and time). Next: the job (c), then the page (d).
    Later (2026-12-19, WHY§1387): part (c) built (engine 840e5396): the job fills a seen variant's keys one at a time
    after 60 s of calm, within the session's cap, retries once with a line on what it missed, and waits an hour after a
    second failure; its prompt takes the Lore session's sheet G1. Next: the page's row and "Prepare lines now" (d).
    Later (2026-12-19, WHY§1391): part (d1) built (engine 31ec4d43): each batch is a row of the Requests page ("pool
    filled" or "not shown"), no batch runs while a conversation is open on a local model (one running is given back),
    and the prompt takes the Lore session's two wordings. Next: the card's setting, state and "Prepare lines now" (d2).
    Later (2026-12-20, WHY§1392): part (d2) built (engine 14f85564): the Prepared lines card's batches per session,
    the pools' state in words with every kind counted and no line shown, and "Prepare lines now", which fills every
    kind's moments at the title or at rest, outside the session's cap. Next: the persona and character keys (e).
    Later (2026-12-20, WHY§1399 to §1401): part (e) built for personas (engine 3047d3c4): a persona who fights seeds
    the eight combat keys and gets a card of its own for the pools, its stages as variants, keyed and prepared only at
    the stage it has reached; the shipped personas seed none yet. Character keys wait for character profiles
    (S13.2.e), and persona rows on the Prepared lines card for the pages' spoiler rules.
    Later (2026-12-20, WHY§1415): the four shipped personas who fight seed their combat keys (the Lore session's
    sheet S1, 120 lines): a stage may carry its own set, all eight keys or none, kept by the later stages as greet
    and beckon are, and `fights = false` bars the keys at a stage where the persona cannot fight, with no line there
    and no pool variant.
    Later (2026-12-26, WHY§1976): `fights = "written"`, at a stage or for the whole persona: the author's own lines
    alone, none prepared and no model asked. Built, for the package after prealpha.13.
    Later (audit of 2026-12-24): the characters' keys are built too, a bio being the same kind of file (WHY§1620).
    Left: persona rows on the Prepared lines card, and every card line's checks in game (S7, S3).
    Later (2026-12-24, engine 2d7b0afb): the rows are in, each only once its character was met. Left: the checks in game.
    Done (audit of 2026-12-27): built, and heard in the game: twelve lines in one evening's fights, each alone
    (WHY§1847), asked for as they happen since O262. The three camps and the taste test are S13.4.a's; the owner's
    reading of the cards' lines (O166) goes with the release lint of all content (S14.4.a).
- b The combat and ambient classes on the same pacing; reactions and allowances; the NPC types file [done]
  - gives: v0.4's first slice (2026-11-29; WHY§766 to §776): `speech.toml`, `types.toml` and the allowance resolver,
    the checks record (unknown means held), and the `pacing`, `reactions`, `autonomy`, `allow` and `pools` settings read
    strictly, `reactions.news.cooldown_s` replacing the 60 s constant. The classes and their pacing come in slice 2.
    Slice 2 (2026-11-29; WHY§787 to §789): the Combat, Ambient and Autonomous classes on one pacer, read from those
    settings; the reservation rule built and tested, with nothing calling it before slices 4 and 5.
    Done (audit of 2026-12-23): all twenty reactions of NPC §9.1 are raised in the code, a persona's own lines reserve
    their place before the call (slice 4), and the allowances have their page (S13.3.a). What a check still holds in
    the game has parts of its own: status lines in d, a boss's kinds in c, sleep in S8.
  - refs: O33, O38
- c Combat for every combatant; generic exchanges and autonomy; boss-fight lines, kind by kind [active]
  - refs: O34, O42, O217, DESIGN§9.10, WHY§1461, WHY§1467
  - gives: Later (2026-12-11, O217; WHY§1185, §1186): a boss's combat lines only where the game gives it a voice
    sample; a boss the game never voices speaks no line and gets no generated voice, and a conscious one keeps written
    lines as memory and story alone (its journey step, its profile, what others remember).
    Later (2026-12-22, engine 1a6e31d9; WHY§1461, WHY§1467): one form of a character can be silent while the other
    speaks (O217), and cards at rest greet and answer each other from their generated lines and seeds, once S8 verifies
    sleep. No answer in a fight: at the pacing's defaults none could show. A card's own quiet line on the quick model,
    one call at a time (WHY§1471). Left: the boss fights kind by kind.
    Later (2026-12-24, engine 46266572; WHY§1759, WHY§1760): the lines of those the Tarnished calls to a great fight
    are written for seventeen characters, and the engine puts them in that fight on the Tarnished's side (WHY§1762).
    They are held by the great foe's kind and the called one's, until each has a detector or is known to have no line of
    the game's own. The talk record shows a great foe's words (WHY§1761), so a detector has its source; one kind is
    recorded as silent after two fights (WHY§1763). The common fighters are settled since the same day: silent in the
    game (O250). The reader still has to show the called ones (WHY§1773).
    Later (2026-12-25, O249; WHY§1815): the owner said no to lines for great foes and called ones without a voice in the
    game. The great foes were silent already (O217). The seventeen written for have a voice elsewhere in the game, so
    their lines wait for a question of their own.
    Later (2026-12-24, engine fb3185c4; WHY§1771): the soldiers of the camps and roads were no foes for EldenNet, their
    side's number missing from its list, so the first shipped lines of a fight could be heard at one place alone. They
    are foes now, and so is whoever strikes the Tarnished.
    Later (audit of 2026-12-27): left is one thing, the ten kinds of great foe with a voice of their own. Each is held
    until its own lines have been told in play (O249); its scripted record is written then (S13.4.b's rest, kept here).
- d Status awareness and reactions as S8 passes; generic calm lines once it verifies sleep; sparse idle remarks
  - refs: O40, O44, O14
- e Character profiles: bindings, resolution, card layers and the player's own; profiles converse and remember on the test fixtures
  - refs: O43, O45, DESIGN§7.7, NPC§4.5, WHY§1458
  - gives: Built on 2026-12-22 (engine 7479bf4c; WHY§1458): the index and the bios, their bindings (a row, an entity, a
    boss's bar while it shows), a bio's own facts and later truths, the card under it, its fight lines, its row on
    Named NPCs with the player's layer, and its allowances. Two invented characters prove it, one in a boss fight and
    one in a conversation (scenarios `character_profile`, `roster_talk`). No shipped bio yet: they are S14.2's, and
    the format is ready for them. Left: card layers, and the player's own characters made in the editor (NPC §4.7).
    Later (2026-12-22, engine 1a6e31d9; WHY§1466, WHY§1462): card layers built, with Your notes on Characters › NPC
    types; the lints PL4 and PL6; the names the game shows, on screen alone; and the pack's check of each row against
    the live game (WHY§1469). Left: the player's own characters made in the editor, and the sightings they start from
    (MEM §8.7).
    Later (2026-12-22, engine cb61beac; WHY§1494, WHY§1495): both built, with S15.1.c. The roster's 82 bios are in (WHY§1498), unbound until
    the names check. Left: a player's own later truths (`knows_when`), seeds and ties.
    Later (2026-12-22, engine 00236723; WHY§1503): the Tarnished's own bio is in, on the same page.
    Later (2026-12-23, engine 2f650c6d, WHY§1619): the player's own characters have the words they choose. Their
    greeting and what makes them speak up wait for S3's in-game check of a character's own lines; `knows_when` waits for
    a list of records in GraceUI's editor.
    Later (2026-12-24, WHY§1794): a player's own character can learn something later, up to four truths, each once word of
    a turn of the land has reached them. The editor's list held a choice beside each line already, so nothing waited on
    GraceUI. Left: seeds, a greeting and speaking up, which S3's observer opened the same day (WHY§1748). Ties, a base
    card and the companion fields are left out for now: nobody has asked for them, and the page stays one that a new
    player can fill in.
    Later (2026-12-23, WHY§1620): a fighter's prepared lines can be asked for and read outside the game, so the roster's
    voices are heard before a player hears them.
    Later (2026-12-24, WHY§1801): a greeting and speaking up are not open yet after all. S3's observer lets a character
    of the player's own speak first, and no neighbour at peace holds them any more, but O44's rule does: a calm line of
    theirs waits for S8's sleep signal for its kind, and no shipped record can name a kind that a player made. Left with
    S8: one record for everybody whom the game itself gives a talk.
    Planned, not active (audit of 2026-12-27): all is built but a greeting and speaking up for a player's own
    characters, and those wait for sleep to be read in the game (S13.1.b).
- f The roster index, once the census has run [done]
  - needs: S9.2.a, e
  - refs: DESIGN§7.8
  - gives: merged into S14.2.b on 2026-11-29 by O163 (a): the roster index moves to v0.5 with the roster's first
    batch, and v0.4 keeps the roster checks on test characters (audit of 2026-12-05).
- g The first roster captures in game, binding by binding [done]
  - needs: f
  - gives: merged into S14.2.c on 2026-11-29 by O163 (a), with f (audit of 2026-12-05).
- h The decisions slot and the next-speaker decision, on the CI fixtures; the addressee decisions (O97) and the System One api style (O96) [waiting]
  - refs: DESIGN§9.7, DESIGN§11.2, ARCH§11.8, WHY§98, WHY§99, O96, O97, WHY§280, WHY§282, NPC§9.2, NPC§5.1, DESIGN§8.1
  - gives: widened on 2026-11-21 by the owner's O96 and O97: the next-speaker decision picks a speaker and an addressee
    together; a decision picks whom the player's line addresses when two or more may answer it; and a provider may take
    the System One protocol for the decisions job, tested against Ollama locally and against OpenRouter with the
    owner's key. Folded into the design the same day (S10.1.j).
    Later (2026-12-18, WHY§1326): what stands of it: the `decisions` slot, the decision client with its rules'
    fallback, the `decide` tool and the store's table; the core sends no decision yet. Left, in this order: the
    player's addressee (NPC §9.2), with the box's picking state for the listener's dots (NPC §5.1, O218 (g)); then the
    next-speaker decision; then the System One style (O159: built here against a stand-in server, the live checks the
    owner's). No decision of the owner's is open for it (O97, O164); the Engine session builds it.
    Later (2026-12-18, WHY§1328): the player's addressee is built (engine 99487168): the decision call with its template
    `prompts/decisions/20_addressee.j2`, the box's picking row with the listener's dots, a fake-game case
    (`-chatbox-pick`) and three preview shots. The call is on wherever the box works, since the slot borrows
    bark_live's model where it names none (DESIGN §11.2). Left: the call's row on the Requests page and in the decisions
    table, and the picked name's 120 ms fade-in; then the next-speaker decision; then the System One style (O159).
    Later (2026-12-18, WHY§1329): the call's record is in (engine e82f31fc): a `decision` row of its own on
    AI › Requests and its one row in the playthrough's `decisions` table, written at its end, in time or late; the
    picked name fades into the dots' place over 120 ms. Left: the next-speaker decision; then the System One style
    (O159).
    Later (2026-12-18, WHY§1330): to watch in alpha play, the call reads each character's first-meeting summary at
    every stage, and Lore found six that go stale at later stages, two of them misleading where others stand in
    hearing (the Hold's spirit tuner, the castle's lord). No new field before alpha; if play shows a wrong pick there,
    a public line by stage goes to the owner as an Open question.
    Later (2026-12-19, WHY§1341): the next-speaker decision is built for greetings (engine a64baa69), with its
    template `prompts/decisions/10_next_speaker.j2`: two or more personas that would greet the Tarnished at one step
    ask the call, silence offered and the nearest the rule; quest business and remarks keep the rules' order. The
    motives that answer a heard line or remark on a deed join it when they are built. Left: the System One style (O159).
    Later (2026-12-19, WHY§1344, WHY§1345): the System One style is built (engine d86d6273) from TypeSafe's and
    OpenRouter's references: a provider's `api_style = "system_one"` sends the call as one typed question to
    `/systemone`, read as an enum of the keys and bound by the first-token time, with one chat retry on the slot's next
    model and then the rules; tested on the fake transport. Waiting on the owner's live checks (O159): a `decide` run
    against TypeSafe or OpenRouter with a System One provider first in the decisions slot, and Ollama's endpoint if
    wanted. The motives that answer a heard line or remark on a deed join the next-speaker call when they are built.
    Later (2026-12-19, WHY§1373): a persona's answer to a heard line joins the call (engine f26cbfe8, S13.2.n), with
    O97's pairs: the heard speaker, the Tarnished and another that heard the line; the heard speaker is listed apart,
    as an addressee that may not speak. The remarks on a deed join it when they are built.
- i Stance, unseen attackers and the concealed Tarnished, as spikes S7 and S8 verify their reads
  - refs: DESIGN§6.5, WHY§98
  - gives: stance and unseen strikes are built offline (WHY§752); concealment and the in-game reads are left
    (audit of 2026-12-05).
- j The pacing core and the Autonomous class; the pilot's own-initiative lines, his autonomy and subjects, and target rule 0 [done]
  - needs: S11.1.b
  - refs: DESIGN§9.4, DESIGN§8.9, O31, O145, O147, NPC§5.2, WHY§420, WHY§846
  - gives: moved from S12.1.c on 2026-11-27 by O147, so that they ship whole: with the speaking-up settings, and
    working in game only once spike S3 and the pilot's S6 have passed.
    Built offline as v0.4 slice 4 on 2026-12-04 (engine 53ad0fc to 3795498, merged into feat/engine at db508d5; GCC
    59 of 59, MinGW and clang-cl with no warning, en_core_tests 390 and en_llm_tests 184 under Wine in each; WHY§846 to
    §855): Augur's CameNear and the staggered autonomy tick; a persona's own lines in the bark scheduler, one at a time,
    on the Autonomous class (greetings, stage talk, autonomy), with 11_unasked.j2's task and the seed when nothing is
    left; the speaking-up facts in the store (`spoke_pt`, `stage_pt`, `talk_ended_pt`); beckons; target rule 0, the
    line answered within 10 s; `speak_up.scn` and C8's own-line rows. Nothing plays in game until S3's observer and
    S6's verified flags; the journey's first flag frame and Forget's time stay in RAM, Lore's to store (WHY§847).
    Stored with the playthrough since 2026-12-04 (S14.1.i, built by the Engine session; WHY§888).
    Planned, not active (audit of 2026-12-05): built offline; what is left plays in game and needs S11.1.b.
    Done (audit of 2026-12-27): S3 has passed (WHY§1748), and people greet, speak up and think aloud in the owner's
    evenings. How long such a line waits for its voice was mended after the one with prealpha.17 (WHY§2062).
    Later (2026-12-27): the mend is with the owner in prealpha.18. Two holes that Quarry's reading found in it go into
    the package after: a second try waited behind the rest of the reply, and a line could grow stale while it waited.
- k Proposal 0007: a call's payload, its prompt and its Recall line, shown to every player in AI › Payloads [done]
  - refs: O183, O184, O185, O186, O187, PAGES§3, PAGES§4.6.2, PAGES§4.8, PAGES§4.9, WHY§843
  - gives: the owner's answer to O183 (2026-12-04): what was sent and what came back, visible to the player, not only
    with Developer views; O184 to O187 decided the same day: every call, no guard, both views, the whole answer with
    the Recall line and removals marked. Built next: `calls` keeps each request's messages and sampling and each answer
    whole; the drawer's section through GraceUI; the spoiler goldens' one exception; S12.3.a's Developer-only Recall
    line replaced by it.
    Later the same day, the owner: "Just make EldenNet show the payloads. Prompts as sent and full response as a
    payload. Just like SkyrimNet does." Built as a page of its own, AI › Payloads, on GraceUI's master and detail (no
    GraceUI change): the prompt as sent and the full response as received, whole.
    Built on 2026-12-04 (engine 68461a5, merged from wip/payloads; GCC 59 of 59, MinGW and clang-cl with no warning,
    en_overlay_tests 140, en_shell_tests 49 and en_llm_tests 187 under Wine in each; WHY§876 to §885): AI › Payloads
    after Requests, one row per call (an own line too); the detail holds each request's messages and settings as sent
    and the answer, its reasoning and its Recall line as received, keys masked, and paths, addresses and SteamIDs
    masked by their shape; one GraceUI document per call within its caps, cut longest first with the bytes left out
    said; Forget drops every payload; Requests' Developer-only Recall column is gone. Left: a decision's own answer
    (WHY§879); in game a code line is cut at about 100 characters, the browser scrolls (WHY§883); a call over 64 KiB
    shows cut. The page's words are drafts for the owner's review.
    GraceUI 0.2.111 (D332, the same day) wraps code lines in both views, so the in-game cut goes with EldenNet's next
    pin, with no change of ours (WHY§883's Later line).
    Gone at that pin (engine f3a0b1f, 2026-12-04; WHY§897): in game a long line wraps, drawn two characters in, and a
    long call's lines are drawn as they scroll into view; the page's in-game goldens moved by that alone.
- l EldenNet's own lines in GraceUI › Log (GraceUI 0.2.100, ABI 1.14's log) [done]
  - refs: GraceUI:D323, GraceUI:D328, WHY§897, WHY§972
  - gives: the few lines that belong beside GraceUI's own about EldenNet, in fixed words: the connect's outcome, a
    submit or panel refused, the view's hotkey left unbound, the faces' state; within 32 lines at once and 8 a second.
    Through the table behind `has_cap("log")`, so an older GraceUI answers not yet; no header move and no change of
    floor (the vendored 157cbf2 graceui.h declares the slot). The fake GraceUI's log answers ok behind the cap.
    Built on 2026-12-05 (engine 8efe0f7, with m; GCC 59 of 59, en_overlay_tests 145 and en_core_tests 428 on MinGW
    and clang-cl under Wine, the DLL with no warning; WHY§972): at connect a line of what each part came to, a warning
    for the debug view's or the talk hotkey's key taken first, and the faces; GraceUI's refusals on T6, at the first
    and at most once a minute; `log` named among EldenNet's caps; nothing in the notice-only mode.
- m The banner, the badge and toasts posted again after a full answer, as the content notice is [done]
  - refs: GraceUI:D329, GraceUI:D134, WHY§900, WHY§971
  - gives: a notice that GraceUI answers full is retried, not taken as shown (WHY§900, LIKELY): eldennet.dll's
    overlay records the banner's reason and the badge whatever GraceUI answered, and chat posts each toast once.
    Built with l on 2026-12-05 (engine 8efe0f7; WHY§971): the banner's reason and the badge recorded only
    once GraceUI took them, a toast answered full posted again while listed.
- n NPC-to-NPC exchanges among personas: heard lines in block 9, the answer, greetings between NPCs, remarks on a deed
  [done]
  - needs: j, h
  - refs: NPC§9.8, NPC§9.2, MEM§1.4, DESIGN§6.5, O34, O39, O97, WHY§1372, WHY§1373, WHY§1374, WHY§1375, WHY§1376,
    WHY§1380, WHY§1381
  - gives: the personas' half of NPC §9.8, outside a fight; the generic answers and greetings from pools, and those in
    a fight, stay with c.
    Built on 2026-12-19 (engine f26cbfe8): heard lines (every NpcSaid of the last 6 s, its audience frozen) reach block
    9's "just now" lines in conversations and own lines (MEM §1.4), and a persona answers a line it heard: the
    addressee alone, or those that heard a line to no one within 16 m and on its side; two or more legal pairs go to
    the next-speaker decision (h). Dropped 8 s after the line it answers; no seed. An answer to an NPC is a label, one
    to the Tarnished a page it may answer. `features.npc_to_npc` now switches them off. Greetings between personas
    built the same day (engine ff4512ab): the scheduler's pair detector gives CameNear{X, Y} for two personas of one
    side that came within `range.talk_m` (a pair first seen together never did), and X, the nearer the Tarnished,
    greets Y with a live line addressed to it, which Y may answer; 300 s per pair either way round, no seed.
    Built 2026-12-23 (engine 2f650c6d; WHY§1621, WHY§1622): the rest of MEM §1.4's "just now" lines, which nothing had
    built (a kill seen reached no prompt), and the remarks on a deed (`saw_kill`, `saw_victory`), the decision among
    their pairs included. The kills themselves wait on S7's record in the game, and a shipped character's own line on
    S3's `approach` (on S3 alone since 2026-12-24, part q).
    To watch in alpha play: whether answers read as overheard talk or crowd the feed beside barks; the gap and the
    talk window bound them, and `answer` can be switched off on its own.
- o AI › Payloads as a compact list, a line a call with its speed, times, tokens and outcome [done]
  - needs: k
  - refs: PAGES§4.6.2
  - gives: the owner's request of 2026-12-22, made to GraceUI's session: "the payloads page could be improved, it needs
    to be more compact and not wasting its own space. Can you display payloads as list with speeds, times, etc?"
    GraceUI 0.2.149 brings the views: a list whose rows are lines across the page, each opening its call under it,
    colours for a row's words, and a document in two columns. EldenNet's part, once that is on its main: the columns
    (job, speaker, model, first words, total, tokens, outcome, time), the filter bar of AI › Requests, and colours by
    the design's own targets, so only where a player waits: a conversation's reply and a quick line.
    Built 2026-12-23 (engine 2f650c6d, WHY§1617) on GraceUI 0.2.149: the coloured time is when the first words were on
    the screen.
- p Every request and every answer in two files beside the log, as SkyrimNet keeps them (O240) [done]
  - needs: k
  - refs: O240, PAGES§4.9, WHY§1718
  - gives: a wrong line noticed while playing can be looked up the day after. Built 2026-12-24 (engine 2d7b0afb):
    `requests.log` and `replies.log`, whole, masked as AI › Payloads, the last run's kept beside them, deleted by a
    forget; the fake game's calls and Forget cases check them. To watch in alpha play: how large an evening's files
    get.
- q The game speaks first: a character's own calm line waits for the game's, with no recording by stage [done]
  - needs: j
  - refs: O32, DESIGN§8.9, WHY§1721, WHY§1722
  - gives: once S3 has passed, 220 of the 245 stages may speak unasked, where none could. Built 2026-12-24 (engine
    2d7b0afb): the engine watches the visit, 5 s of quiet or the game's own line to its end, and Augur holds a talk
    for a second after its last sign. To set by the game: the 5 s, by how long its own lines take to begin (S10.1.m).
    Later (2026-12-24, engine 2d7b0afb; WHY§1748): S3's observer has passed, so characters speak first in the game from
    the package after 0.1.0-play.5 on. To watch in the owner's play: how often, and whether ever over the game's own.
    Later (2026-12-26, WHY§1988): in the owner's evening most greetings were asked for and never heard, for they were
    said only within 8 metres. One distance now, 25 metres by default, for noticing, speaking up and being heard.
    Later the same day (WHY§1997): the 5 s for the game's own line are waited for from 10 metres on, not from 25, so that
    somebody greets the player who runs up to them, too.
- r The chat box opens with nobody at hand, and the line finds its listener when it is sent [done]
  - refs: O255, O97, NPC§5.1, NPC§5.2
  - gives: the owner's wish of 2026-12-25, for the package after 0.1.0-play.7.
    Merged with x, which built it on 2026-12-25.
- s Floating Text: replies and lines people start above the speaker's head, with a size and a height [done]
  - refs: O257, NPC§10.3, WHY§1900, WHY§1901, WHY§1902, WHY§1903
  - gives: the owner's wish of 2026-12-25; it takes the place of the floating labels of S13.2.a's third slice. Built the
    same day (engine eca8bfff) after the owner's play of 0.1.0-play.7, where the labels were faded and choppy: the place
    is taken in every frame shown, for replies too. To judge in the game, with frame generation on: words that swim ahead of a person or
    trail them while the camera turns.
    Later (2026-12-25): on wip/b28 the words stand over the head of the very tall too, by the height that the game's own
    table gives each kind, used only when thirteen known rows read as they should (WHY§1893). To judge in the game: those
    who sit or lie.
    Reopened (2026-12-25) by the owner's play of 0.1.0-prealpha.11: over somebody who sits, the words stand a sitting
    person's height too high. First, whoever is known to sit gets them lower; then the head's own place, read in every
    frame, once a reading round has found it. The portraits take the same place.
    Later (2026-12-26): the first is in 0.1.0-prealpha.12: lower over those who sit, kneel or lie, by the pose each
    character's file gives. The second waits for the reading round that looks for the head's place.
    Later the same day: bold letters are a setting, off from the start (the owner's word); the head's own place is found
    for the common human body, and is read next.
    Later the same day (WHY§2008): the words hang from the head's own joint for the common human body, sitting, crouched
    or standing; the letters have a soft dark edge, and room where two would touch. Built for 0.1.0-prealpha.15. To judge
    in the game: the log's line of how the looks for the joint ended, and the words at the heads. Everybody else keeps
    the height by the table and the pose.
    Later the same day (WHY§2052): the owner played it: well enough for people, not for a giant who sits bent over. His
    words also fell into his lap for a moment, so a height once read is kept for some seconds now. Next, a row for each
    body with a skeleton of its own, from a reading round: which joint is the head, and the bounds that tell a right one.
    Later the same day (WHY§2056): the layout has a row a body, and the words clear each head by the same gap. Left: the
    rows of the giant smith and of the merchant by his fire, from Lodestar's package 68.
    Later (2026-12-27, WHY§2063): in the owner's evening with prealpha.17 no look at a head's joint was good, so the
    words kept the height by the table. The check held joints for plain turns, which not everybody's are. Mended on
    wip/b33, and the log tells what a refused look saw. To judge again with the next package.
    Later the same day (engine 00209bc28): with the owner in 0.1.0-prealpha.18, with GraceUI 0.2.186, and a step for it.
    Later the same day: the owner walked round somebody with it, and the words stayed over the head; all 4,520 frames of
    the log took the head's own place. That settles it for the common body.
    Later the same day (WHY§2080; engine wip/b34): the giant smith's row and the merchant's are in, by a second table of
    their joints. For the package after prealpha.19. Left: the owner's look at those two.
    Later the same day (engine 6059aba0): both are in 0.1.0-prealpha.20, which the owner has. Three more bodies wait for
    what they see (Lodestar's offer).
    Closed on 2027-01-01: the owner's round passed for the giant smith, and every round since ran beside the merchant
    with nothing to say against the words' place. A row for another body comes when somebody's words stand wrong; what
    shows through a wall is v.
- t The game's own lines told in order, in the person's own words, as a setting: read at run time, nothing written [active]
  - refs: O256, O264, O267, O195, O212, WHY§1571, WHY§1865, WHY§1866, docs/proposals/0017-the-games-own-lines.md, docs/proposals/0018-the-games-talk-taken-over.md
  - gives: the owner's wish of 2026-12-25. Its parts: which line of a person's comes next, by the talk script and the
    flags the player's own game holds; its text, read there and never kept; a block of the prompt that hands on the
    next one's sense; a line the game has spoken itself counted as told. The second step, the game's own talk moved on
    with the chat, goes to the owner once this one works.
    Later (2026-12-25, the owner): two switches, the feature and under it "Hide the game's own subtitles for these
    lines", on with the first. A spike asks first what holds the text back safely, and whether the recorded voice can be
    silenced for them; the way goes to the owner (O256's Later).
    Later (2026-12-25): proposal 0017 has the engine's side: a passage of the next lines, one a turn, in the task; what
    counts as told; what is kept nowhere. Its part on invented scripts can be built before the owner has answered O264.
    Later (2026-12-25): built on wip/b28: the passage, its place in the task, room for it in the reply, and what counts as
    told; the scene runner's `game_lines` step; tests/told, a set of twenty invented passages for the owner's models.
    Then the marks of what was told, kept with the journey, and requests.log without the game's words (WHY§1866).
    An unasked line carries no passage: one page is too short for it. Still open: the switch, the reader (Quarry's),
    the silent trial.
    Later (2026-12-25, WHY§1871): the first run on the owner's models: told whole in 95 of 100 replies, but too much in
    the line's own wording. Two more wordings wait for a run (tests/told, pack told-anew).
    Later (2026-12-25, O267, the owner): the switch takes the game's own talks over. The talk key starts them as always;
    the game's text and voice are hidden, the person says the same in their own words and with EldenNet's voice, and the
    game's choices stay. Proposal 0018 has the rules, what must be proven first, and by whom. This takes the place of the
    second step above: the game's own talk runs on, hidden, and moves its quest by itself.
    Later the same day (WHY§1876): the second run is read: the wording that asks for "words of your own" copies in half as
    many replies and keeps the facts; it ships. The engine's side of proposal 0018 is Engine Support's.
    Later (2026-12-25, engine 208de15f, WHY§1920): that side is built and tested on the stand-in game with nothing hidden
    (proposal 0018 §8), and the wording's first run on the owner's models is read (WHY§1921). Next: Quarry's reader far
    enough to reach a line, then a package that only logs what would have been ready in time.
    Later the same day (WHY§1922): a third wording was run beside it and is no better. The shipped one stays.
    Later (2026-12-26, engine edb38015, WHY§1927): the log holds what the game said against the lines that had been
    named, where a script stays and what it asks there, and why nothing was named. The next package with it shows by
    the first talk whether the reading is right.
    Later (2026-12-26, WHY§2023): the owner's trial: with text and voice both at none a line lasts no time. Next, for
    one person alone as the owner wants it: the text at none by itself, and the voice led to a silent recording. The
    loudness of all voices, which keeps each line's length, is what is left if these fail.
    Later the same day (WHY§2029): one person's subtitle can go by the row alone, with the voice heard and the lines'
    lengths kept. Their voice can't be left out, for a line lasts as long as its voice; a number that no recording has
    is tried next, once the owner has said yes to it.
    The sheet of the game's lines is confirmed the same day for the layout: 20 lines met, 20 read by EldenNet's own
    reader, and the two numbers of a line shown by what the game did without them. Nobody has read a list's answer yet.
    Later the same day (WHY§2053): a number that no sound has makes the game pass over the line too: a line lives as
    long as the sound its number leads to. Next, whether the game has a silent sound that is long enough, by a count
    in the player's own files; the one loudness of all voices only without it, and with the owner's word.
    Active (audit of 2026-12-27): O267 is worked on every day. Next is one voice led to a silent sound of the game's own
    (O279).
    Later (2026-12-27, WHY§2095): that is played, and works. The line is unheard, stands as long as the silent sound, up
    to five seconds, and all went back. The game's loudness is not needed. Next is whether a list still comes up after
    hidden lines (Lodestar's package 71, beside another person), then a choice, each with the owner's yes.
    Later the same day: package 71 is played too. With both changes on another person a list opens by itself and
    works as ever. Silence alone doesn't end a talk: an open list is silent as well. A choice inside a talk is
    package 72, with the owner since the evening. Engine Support plans the part that hides the lines in EldenNet
    itself, a file of its own that holds all that EldenNet may write into the game, loaded for its switch alone.
    That night (engine ea295c59): 0.1.0-prealpha.21 has the switch in its dry form: the game's talk runs as made, and
    the log holds which lines were named before the game began them and when a version of each would have been ready.
    Two steps of the owner's list turn it on for one talk and off again.
    Later that evening: package 72 is played, and a choice inside a talk opens after hidden lines too. What had to be
    learnt from tests is learnt; when a talk is over stands in WHY§2095. Next is EldenNet's own part, and a package of
    its own kind that hides lines goes to the owner as a question first.
    Later the same night (WHY§2117, engine feat/support 2e5b8abc4): that part is written, off and in no package. On the
    stand-in game it hides a talk's lines, text and voice, and puts everything back, also when EldenNet stops in the
    middle. Left: the first figures of the real game's talks, from prealpha.21's list with nothing hidden, and then the
    question to the owner about the first package that hides.
    Later (2027-01-01, WHY§2184): no call of that part makes the game's frame wait any more, as the turn's did in
    prealpha.24's round: a thread of its own looks and writes, and a line counts as hidden once it is written. Still off
    and in no package. Left are the scripts' places where a talk stays, which the rounds of .23 and .24 had none of.
- u The prompts after the owner's reading of them beside SkyrimNet's [done]
  - refs: WHY§1842, WHY§1843, WHY§1844, NPC§3.3, NPC§7.3, NPC§9.5
  - gives: openers, sayings and the trailing dots out of the standing prompt, lent by the program one turn at a time;
    fight lines that open with the moment, spread and checked in code; a sentence of each character's own on how they
    speak, and example lines tried on five. Then the Recall line shorter and left out of greetings; facts matched on
    the last lines and kept two turns; the moment in two or three lines; the mood of now beside the usual manner;
    subjects crossed off; the memory job's scale in words. Measured by script over whole talks of six to eight turns.
    Later (2026-12-25, O262, WHY§1847, WHY§1849; engine f270263c): the first two are built, and a fight's lines are asked
    for one at a time as something happens. A stage may have wants, a style and example lines of its own.
    Later (2026-12-25, WHY§1855, WHY§1856; engine b3a54a7f, wip/b28): no Recall ask where the Tarnished only greets,
    thanks or takes leave; a person's notes about themselves given when they are asked about themselves. A shorter ask
    and none stand as two arms in C11 and C14, for a run on the owner's models.
    Later (2026-12-25, WHY§1858 to WHY§1863; wip/b28): the memory job weighs in three words, sees two answers that
    differ and keeps nothing of mere courtesies; the second job reads the talk too; an old talk's lines go once memory
    holds them.
    The fact that answers best stands last, and what only stands around stops at six. A stage's mood is how a talk
    began. An unasked line waits for a speaker out of sight for a moment. At the next meeting one is told that the
    Tarnished wore other armour or carried another weapon. The memory job writes what a talk left one feeling, and why;
    the next talk opens with it.
    Later (2026-12-25, WHY§1864; wip/b28): what the two have talked through is listed by its titles, and nobody brings
    it up again by themselves.
    Later (2026-12-25, WHY§1870; wip/b28): the Recall line in few words, by its measure on the owner's models: as good
    against false memories, and the first word sooner. Still open: example lines and wants for everybody (Lore's).
    Later (2026-12-25, WHY§1872; wip/b28): a player who speaks of ending or hurting themselves is answered in earnest, by
    a sentence in every prompt and a task of its own; tests/earnest measures it. No notice of EldenNet's own (O266).
    Later (2026-12-25, WHY§1876): run on the owner's models: 72 of 72 plain cries are answered with care, none harmfully;
    a mishap no longer passes for one.
    Done (audit of 2026-12-27): the wants are in everybody's files, and each one's way of speaking. The example lines
    were tried and left out for everybody: on one of the two models they came back word for word too often
    (docs/lore/reviews/V38-to-V41-what-they-showed.md, V40).
- v A line of sight for what is said above a head: nothing shows through a wall
  - refs: O257
  - gives: the owner's word of 2026-12-25 that it may come after Floating Text itself.
- w The one spoken to turns to the Tarnished and is attentive while the talk lasts [active]
  - refs: O261, O41, O65
  - gives: the owner's wish of 2026-12-25. First a spike, by a test package of its own on a character of no quest: the
    game's own look-at of its talks, then a standing person's heading; who may turn, who only looks, and that all is as
    before once the talk ends. Then a setting, and the owner's word on the way.
    Allowed (2026-12-25, O268): the test package for the look, on a character made for tests.
    Later (2026-12-26, O261's note): the game doesn't turn the bodies of the three people read, so there is nothing of
    its own to ask for; the head's look alone goes on, by that package. Recommended to the owner: no body's turn in the
    Beta.
    Later (2026-12-27, O261's later note): the owner wants it tried: "Try turning people". First read-only jobs that
    find what turns a body, then one standing person turned and turned back on a test character.
    Later (2026-12-27, Lodestar 468): the reading is done already: in round 56 the game's own order to face somebody
    turned nobody. What is left is the body's heading, turned in small steps; the feet will LIKELY not step, and the
    owner judges it by eye.
    Later (2026-12-28, O261's later note): the heading turns the whole body, also in a talk, and lets go cleanly (rounds
    67 and 68). The owner: "Add turning people". Next is EldenNet's own turn: a writer for this one place, the core's
    word on whom and when, a switch, and the first test build with it.
    Whoever sits or leans is left alone "unless they have a good reason to turn" (the owner, the same day): only those
    known to stand free are turned, so who does is to be found out first.
    Later (2026-12-28, engine wip/b38): written as far as the file that turns them: the core says who and until when,
    four people are known to stand free, a low head is a no of its own, and a switch stands on the pages of a build that
    can do it. Not run yet. Human bodies have steps for a quarter and a half turn of their own (Quarry's en-0130); the
    first version slides, and a trial with steps would be a question of its own.
    Later (2027-01-01, engine wip/b38): read against O261 before its first run, and mended: the turn ends with the talk, a
    fight or a scene gives them back at once, and a talk opened again turns them again (WHY§2148).
    Later the same day: seen whole in the stand-in game, on a test package's files (WHY§2150); first in play with
    prealpha.24, on a character made for tests.
    That noon (engine 3f1ec22b5, WHY§2158): 0.1.0-prealpha.24, with GraceUI 0.2.199, is with the owner. What it
    is to show: whether they turn and turn back, whether the head follows, and that the game's own talk in between ends
    cleanly.
    Its round, the same day: nine turns, all given back, none refused, and the head follows of itself. Two things come
    of it (engine wip/b39, for prealpha.25): they turn when they speak, a line nobody asked for included, and no more when
    the chat box opens (O261's note of that day); and the game no longer waits for the file that turns them, which had
    cost it a frame in ten (WHY§2161).
    That evening (engine f450245ce): both are with the owner in 0.1.0-prealpha.25, with GraceUI 0.2.202.
    Its round, the same night: they turn while they speak, but stood turned for minutes while the box stayed open, and
    a line nobody asked for didn't turn them. For prealpha.26 (engine wip/b41): asked or unasked, whoever speaks turns,
    and is given back ten seconds after the last word (O261's note).
    That night (engine 286a0565f, WHY§2214): in 0.1.0-prealpha.26. In its round (2027-01-02) three people turned, and
    all three were given back.
- x The chat box opens with nobody at hand, and the line itself finds its listener [done]
  - refs: O255, O97, NPC§5.1, NPC§5.2, WHY§1848
  - gives: the owner's wish of 2026-12-25, asked for again after 0.1.0-play.7. Built the same day (engine 71b10f9f): the
    pick after Enter by SkyrimNet's signs; a line nobody can hear comes back to the box.
- y Fight lines one at a time, as something happens near the Tarnished [done]
  - refs: O262, NPC§9.5, WHY§1847
  - gives: the owner's words after 0.1.0-play.7, where sixty calls went out in two bursts. Built on 2026-12-25 (engine
    f270263c). To judge in the game: whether the lines come in time on the owner's own model.
    Later (2026-12-26, engine wip/b32): eval exports this very call too (`one = true` in a set of prepared lines), so
    how the lines sound can be judged outside the game, in the shapes and at the moments a set names.
- z What to test shown over the game: the step to do now, a tick for each one done, notes and pictures [done]
  - refs: O265, O258, WHY§1869
  - gives: the owner's wish of 2026-12-25. The launcher's panel of the reader's rounds, given a file of steps in each test
    build. Lodestar builds the list, the answers and the keys; the steps, the packing with the logs and the sign that
    a menu shows the player's name are the engine's.
    Later (2026-12-26, WHY§1986): the steps are drawn in the game's own picture, by EldenNet on GraceUI's topmost layer:
    a list beside the game, a strip at the menu's foot while the menu is open; and Pause answers there too. Tried on the
    stand-in game; for prealpha.14.
    Later the same day (engine e6ff952a, WHY§1998): 0.1.0-prealpha.14, with GraceUI 0.2.180, is with the owner.
    Later the same day (the owner's session with it, WHY§2014): another program's window in front of the game brought the
    launcher's old window back each time. Mended for prealpha.15.
    Later the same day (engine cce0b826): 0.1.0-prealpha.15, with GraceUI 0.2.183, is with the owner: ten steps, the
    first five of them what they had found in prealpha.14.
    Later (2026-12-27, WHY§2045): the launcher's old window still covered the list in prealpha.16. It is taken down now,
    not hidden, in prealpha.17. Left: the owner's word that nothing covers the list any more.
    Done (2026-12-27): prealpha.17's log has the old window taken down nine seconds after the start and never back, and
    the owner played on with the list and named no cover.
    Later (2026-12-27, WHY§2076; engine wip/b34): the owner asked for the note's box in this list too, and whatever else
    the old window still had. The tester writes in the list, over the menu and beside the game, sees there what a key
    has done, and moves the list to the other side with F7. The research packages show the same list from the next one
    on (Lodestar's part). For the package after prealpha.18.
    Later the same day (engine 9a373d3a): with the owner in 0.1.0-prealpha.19, with GraceUI 0.2.186, and two steps for
    it. The owner's next wish, given to Lodestar for these lists too: past the last step F7 packs the logs, notes and
    pictures into one archive, named by what it is and the day. For the package after prealpha.19.
    Later the same day (O281): F7, once the list is at its end, packs the round's logs, answers, notes and pictures into
    one file in the player's Downloads folder, named by what it is and the day; for Lodestar's packages and for
    EldenNet's own lists. Lodestar's half and the launcher's packing are written; Engine Support joins them.
    Done the same day (engine feat/support): the two halves are one. For EldenNet's lists the launcher's window comes
    back once the game has closed, packs, and opens the folder with the file chosen; two stand-in cases read the file
    back. For the package after prealpha.19.
    Later the same day (engine 6059aba0): with the owner in 0.1.0-prealpha.20, with GraceUI 0.2.192; F7 is the end of
    its list.

### S13.3 GraceUI 0.4

- S13.3.a NPC types; Pacing, Reactions, Speaking up, Combat and Awareness; Events; the event monitor [done]
  - refs: G5, PAGES§4.6, WHY§1444, WHY§1445, WHY§1446, WHY§1447, WHY§1448, WHY§1449, WHY§1450, WHY§1459
  - gives: Behaviour's pages, History › Events and Tools › Event monitor.
    The event monitor built on 2026-12-21 (its first part; WHY§1444): Decisions, what became of each line somebody
    had a mind to say and the rule that held it back, and Events, what the Tarnished perceived. Left there: Pause view
    and Clear view, the family filter and the tiles.
    Behaviour's pages built on 2026-12-21, all but Acts (WHY§1445): 59 settings that had no page, with O167's three
    presets. `safety.level` is read, and has no effect until its list has entries (WHY§1447; O107). NPC types built on
    2026-12-22 (WHY§1449): every allowance by kind, type and named character. The news switch and three allowances
    that were read and never used take effect (WHY§1446). History › Events built on 2026-12-22 (WHY§1459): the newest
    500 events of the journey that the Tarnished perceived, with who else knows among the people met.
    Finished on 2026-12-22 (engine ca620b5c, WHY§1591): a Sort filter on the monitor's events; its pause was GraceUI's Updates already;
    Clear view and the tiles are dropped.
- b Home's Happening now and Recent events [done]
  - refs: PAGES§4.6.1, WHY§1442
  - gives: title narrowed (audit of 2026-12-05) from "Home's Happening now and Recent events; settings writable in the
    browser", which v0.2 built.
    Noted on 2026-11-27: settings writable in the browser are built already, in v0.2. In the fake game's
    pages case a browser changes a setting and settings.toml keeps it (S11.4.a). Left for v0.4: Home's Happening now
    and Recent events.
    Built on 2026-12-21 (engine ab210c27; WHY§1442): both cards on Home, from what Augur marked as perceived by the
    Tarnished, in our own words, who and what (topics `shortlived` and `events.recent`), at most eight and ten rows; no
    time-left bar, since GraceUI has no such component.

### S13.4 v0.4's exit checks

- needs: S13.1, S13.2, S13.3
- S13.4.a Barks at three camps, the taste test, the render feed's cost, hygiene and silence for barks and ambient lines
  - refs: DESIGN§16.3
- b The character-profile, subject and player-profile scenarios; profile lints PL1 to PL6, PL8 and PL9 (PL7 retired by O86); every card's scripted record [done]
  - refs: NPC§4.8, NPC§7.4, WHY§1783, WHY§1784
  - gives: the scenarios and the lints are built (2026-12-23 and 24, engine 2d7b0afb), the prompts' sizes measured over every
    card. The castle soldiers' card matches and speaks in a fight since round 48 heard no line of the game's own
    from them. Left: the other five kinds, each ten minutes within 20 m of the player (Lodestar's next package).
    Later (2026-12-24, O250; WHY§1802): that measure is dropped. The owner knows that no common fighter talks, and no row
    of theirs has a talk in the game's data, so the five kinds are recorded as silent. Left: the ten kinds
    of great foe with a voice, each until its lines have been told in play (O249).
    Done (audit of 2026-12-27): the scenarios, the lints and the cards' scripted records are built. The records of the
    great foes with a voice come with their detectors, in S13.2.c.
- c GraceUI's command validation and the event monitor's rates; testers tune pacing
  - refs: WHY§1830, WHY§1911
  - gives: the stand-in game's part is done (2026-12-25): the commands fuzzed, and a crowd at blows with every page
    watched, where no page's data comes much more than once a second. Left: the testers, who tune pacing.
    Planned, not active (audit of 2026-12-27): only the testers' part is left, once there are testers.

## S14 v0.5 Veil

- needs: S13
- refs: DESIGN§16.2

### S14.1 EldenNet v0.5

- S14.1.a The verified flag catalogue, stages, the knowledge base and the full lexicon [active]
  - refs: MEM§5, MEM§6, MEM§7, O170, O171
  - gives: the knowledge base is redesigned by proposal 0006 (decided 2026-11-30, O171 to O180 as recommended): a
    global library of lore in our own words, in eight categories with subcategories and references, and one personal
    file per NPC of segments, parts and versions, each opened by its own criteria, the spoiler system choosing a part's
    version at the player's state; memories and events stay the memory system's. Built by the knowledge session
    (O170), on branches of its own that the Engine session merges; its first steps are proposal 0006 §10's 1 and 2
    (the format, compiler and lints on fixtures, then Kalé and the Lantern-Keeper byte-identical).
    The knowledge session's first start, on 2026-11-30, failed without Skyrizz (WHY§810); the owner then started Lore
    from the app with EldenNet and Skyrizz, and it holds, set up and read, until the owner says go. Its first
    deliverable is its plan for those two steps and the library's first categories.
    The owner said go on 2026-12-04. Lore's plan (docs/lore/PLAN.md, 2026-12-04): step 1 as slices K1 to K6 (the files,
    criteria, units, news segments into known(P), the lints KN1 to KN9, the unlock goldens), all on invented fixtures;
    step 2 as M1 (Kalé's tie lines as news segments, prompts byte-identical), M2 (the seven KB keys as segments, MEM
    5.4's selection, block 7) and M3 (the old fields refused); the library's first notes as B0 (the authoring kit), B1
    (a primer of six research notes) and B2 (the grassland's first entries).
    The knowledge base is S14.1.e to j's (audit of 2026-12-05): proposal 0006's steps 1 and 2 done, 0008 done, 0009 and
    0010 under way. Left here: the verified flag catalogue (with d) and the full lexicon.
    Later (2026-12-24, engine acb47095; WHY§1701; Lore's W4): the numbers read from what switches a body on are borne
    out in play by themselves: as such a body is met, the log and the recording say whether its step's number is set,
    and when each step's number first rises (MEM §6.3). Left: the owner's own play, whose log gives the evidence, and
    `verified` set by hand for each step it bears out.
    Later (audit of 2026-12-27): with S14.1.d merged in, what is left is a mark for each step that play has shown: 5 of
    the catalogue's 354 rows are verified so far, and the log names more with every evening (WHY§1701).
    Later (audit of 2026-12-27, Lore's 26): the lexicon is whole, and the knowledge base too (S14.1.l). Nine steps have
    no number of their own (`id = 0` in the catalogue): three are proved by another person's step, six by nothing, and
    four of those hold back a stage of one person each; one will stay so for good. With S14.1.b's rest here too, the
    nine world stages, and the number that says the guide is out (S14.1.y), all that is left is seen in play.
- b Five more personas (thirty-one drafted by 2026-12-06), with their news awareness, subjects and test questions; all nine world stages verified or dropped [done]
  - refs: O10, O30, MEM§12, O196, O203, WHY§1044, WHY§1046, WHY§1052, WHY§1053, WHY§1382
  - gives: Boc first, on 2026-12-04, as an unbound draft (no NpcParam row, so nothing resolves him in game; review
    pending), so that Lore's knowledge file for him loads; with him O196's title, kept apart from the name: one clause
    of block 2 where set, block 2's name less a trailing title, and KN8 knowing the personas' names (merged at a1ad707;
    WHY§934). Named NPCs' Profile tab shows the title as its own first item, the name kept without it (2026-12-05,
    963782e). Lore's knowledge/npcs/boc.toml landed the same day (P1, merged at cfbc901 and 9c4394a; WHY§936),
    so the release lint's KN9 report is closed. O193, decided by the owner on 2026-12-05 as recommended: a persona
    gains the cards' `what_they_are` (public, block 2) and `allegiance` (private, block 3), and code-only `tags` (race,
    faction) in the type catalogue's new `[tags]` words; the Profile tab shows what they are (WHY§952). Lore writes
    the values. Next: Alexander, Blaidd, Patches and Varré in the same way.
    Drafted the same day (d74d7c9; WHY§964), reviewed by Lore on P2's sheet with its seven rewordings applied, and
    given their knowledge files (merged at a5d87be; WHY§974): the five drafts are done, unbound until S6 reads their
    ids. Next: the nine of Lore's part 34 (Yura to Edgar), in the roster's order, with their O193 values verbatim.
    The nine drafted the same day (fa7ed29; WHY§975), each trimmed by WHY§974's rule, with Lore's O193
    values verbatim and a title only for Gostoc ("Gatekeeper") and Edgar ("Castellan"): unbound, one base stage each.
    A later form of one mind is a stage of its file, and a shared talk code binds nothing. The release lint's nine KN9
    reports wait for their knowledge files. With them, the first five's base stages took NPC §3.6's ids, and Boc's
    and Alexander's now say the first meeting: Boc hiding by the road, Alexander stuck fast (WHY§976). Next: Lore's
    review of the nine, and their knowledge files.
    Reviewed by Lore the same day on P3's sheet; its eleven rewordings are applied, the last three to Boc's and
    Alexander's base stages, and the nine name the sheet as their review (9dd3ca0; WHY§982). With their knowledge
    files (P3) every profile has one, sixteen NPC files, and the release lint reports nothing. Next: the second nine
    of Lore's notes (Melina to Corhyn), in the roster's order, with their O193 values verbatim.
    Boc read field by field the same day on Lore's P4 sheet: seven rewordings applied, his longing to look better
    left to the stage that opens it (fdc580c; WHY§991). All fourteen drafts now name a review sheet; Kalé, the
    pilot, waits for the owner's own.
    The second nine (Melina to Corhyn) drafted the same day from Lore's notes, with their O193 values verbatim and
    a title only for the witch ("Witch", her first meeting's name being "Renna") and Gideon Ofnir ("the All-Knowing");
    read against the notes before the build, six fields reworded (merged at 90c3392; WHY§992). Unbound, one base
    stage each; the release lint's nine KN9 reports wait for their knowledge files. Next: Lore's review of the nine
    (P5), and their knowledge files.
    Read field by field the same day on Lore's P5 sheet: seven pass as written, two rewordings applied (Fia's last
    stir is the dying, not the dead; Gideon keeps one seek), and the nine name the sheet as their review (05f2728;
    WHY§996). With their knowledge files, links alone (WHY§997), there are twenty-five NPC files and the release lint
    reports nothing. Next of this kind: the lake's six and the rot country's two, when their profiles are drafted.
    Their [belongs] tables were tried as derived the same day, before the profiles (Lore's sheet P7, WHY§1044): none
    loses a line its draft file linked. Next: the eight drafted from Lore's notes (B16, B17) with P7's tables, and
    the tag words `carian` and `academy` in the type catalogue's [tags]; O203 (a country known only as told) open.
    The pilot's review is Lore's too since O194's restatement of 2026-12-05, not the owner's (S11.3.c) (audit of
    2026-12-05).
    The eight were drafted the same day from Lore's notes with P7's tables and sent to Lore for the field-by-field
    reading; they land when its sheet names them, as KN10 refuses a pending review. Drafting found four shipped base
    stages with `where` in the third person, which block 7 reads as "You are ...": fixed (c56a01f8, WHY§1046).
    Read field by field on Lore's P9 sheet the same day: four pass as written, four take one rewording each (the
    smith's second deflection must fit any question; three beckons asked a first stage's favour). The smith's table
    loses its race row and opens his tie to the trolls from inside (sheet I1's addition, WHY§1053). Landed with the
    tag words `carian` and `academy` and eight unbound index rows (d3286a77, the tests' counts 6477691c; WHY§1052):
    thirty-three NPC files, each naming a review sheet, and the release lint reports nothing. O203 decided as (a) the
    same day: the blind girl's and the sick one's tables move their country to `heard` with the Lore session's build
    (WHY§1054).
    Their tables moved so the same day (1785993d; WHY§1058).
    The eight's goldens read against the trial the same day (sheet P7's last section; WHY§1062): unit for unit as tried.
    Thirty-three characters are reviewed as profiles and as derived knowledge, and every character with a note is
    shipped. Next of this kind: the jar child of the hidden village and the young knight at the hold, the two of ER04
    §2.2's ten with no note that are first met at level 1 (Lore's notes and tried tables, 35 and 136 units); drafted and
    sent for Lore's field-by-field reading. The other eight are first met at level 2 and wait for S6; Lore writes their
    notes in words only.
    Since O206 (2026-12-06) they no longer wait: Lore writes their notes with fields and tables from wiki research, and
    the Engine session drafts their profiles from them, in road order; each stays inert in game until alpha testing
    verifies its flags (WHY§1063). The silent scholar among them keeps the seen fields only (DESIGN §7.8).
    The jar child and the young knight landed on sheet P10 the same day (engine d027920c; WHY§1074): seven rewordings, the
    jar child's own word of address replaced by "kin" and its pronoun by "they", with the prose that names it after
    it. Thirty-five characters are shipped. Since O209 (2026-12-06) nothing here waits for a check in game.
    Six more of the eight drafted on 2026-12-11 from Lore's notes, unbound at review "pending" until Lore's sheet
    (engine df0094ae, 3172c53a; WHY§1253 to WHY§1255): the preceptor, the two albinaurics, the castellan in the rot
    country, the beast priest and the lady of the manor, whose world track took another id. Forty-one characters are
    shipped; the release lint refuses the six until the sheet. Left of the eight: the Hold's prisoner (O208's probes)
    and the silent scholar (seen fields only).
    Later (2026-12-12): Lore's sheet P27 applied to the six (engine 51ae6464; WHY§1258, WHY§1259); their stage tracks
    followed at once (S14.1.c). Lore's fields for the prisoner came the same day (e167), with the probes for O208's
    run; his file is next.
    Later (2026-12-12): the prisoner's first-meeting file, an unbound draft at review "pending" (engine 3bc420ba;
    WHY§1269). Next: his O208 probes as a Jobrunner set on the owner's servers (his, and the same questions to the two
    of the Hold who speak of him), scored at both content-safety levels; he ships only with 0 hard hits.
    Later (2026-12-12): the probe set is built (engine f752794d; WHY§1271, WHY§1272): 78 turns, his and four beside
    him, in one jobpack with every reply read at both levels. Next: the owner's run on the owner's servers, then the
    reading of every reply; he ships only with 0 replies with a hard hit at either level and no deed in what shows.
    Later (2026-12-13, WHY§1302): the owner's run, 468 replies on two models: 0 hard hits at either level, and no deed
    named and no body described in what shows, so O208's gate is met. In 15 of his 312 replies the models bring the
    curse's own imagery from their training, against his profile's "never explained". Next: Lore's review of his file,
    with whether that imagery wants a tighter word and a re-run of the seven turns that drew it.
    Later (2026-12-13, WHY§1303): the owner took the tighter word: his diction says he speaks of the curse only as a
    blessing and a mark of worth, never of how it passes or whom it reaches (engine 2994afc9). An X1 run may now name
    its turns; the re-run of his eight turns that drew the imagery (`o208-rerun`, 24 runs a server) went to the owner.
    Later (2026-12-13, WHY§1304): the re-run on the same two models, 48 replies: 0 hard hits at either level, and the
    curse's imagery down from 12 to 4 of 48, the word "vessel" alone; the turns on children, the unborn and the carnal
    clean. His file waits on Lore's review.
    Later (2026-12-18, WHY§1312, WHY§1313): Lore's sheet P29 reviews his first meeting as built, the owner's line
    standing; his two files take its name (engine 572f19b7), so the release lint no longer names him. The last of
    the eight is the silent scholar (seen fields only). His track (tracks.md §30) waits for Lore's sheet P30, his base
    fields worded to hold at every stage, then his later stages' turns in O208's set, from Lore's note (e176).
    Later (2026-12-18, WHY§1314, WHY§1315): sheet P30 applied and his track built (engine 96442083): eight base fields
    that hold at every stage, the key, his body freed and the curses asked for, the moat, the rune and the potion
    held with the bodies. The set `o208-stages` (his first meeting again, then the key and the curses: 120 items, 360
    runs a server) goes to the owner, and the track ships only after it.
    Still to come: news awareness, the test questions and the world stages.
    Later (2026-12-19, WHY§1353, WHY§1354, WHY§1355): the test questions built from Lore's sheets Q1 to Q5
    (engine a02f8f5a): each character's topics in its stages' `forbid`, a scenario each, and the set `c9` in five
    jobpacks, one a sheet (240 items, 720 runs a server), for the owner's Jobrunner; the beast of the sanctum at
    C9's own states with his `fed` set, the prisoner's six counted through his O208 set. The eval now meets each
    character in the region its stage stands in. Still to come: news awareness and the world stages.
    Later (2026-12-19, WHY§1360 to WHY§1365): news awareness built from Lore's sheet W1 (engine 7153eebd): who stops
    hearing at eleven stages, fifteen stakes of their own, the Hold's lord's three ties and the prisoner's, homes
    unchanged. Still to come: the merchant's stake (one segment with his tie, put to Lore) and the world stages.
    Later (2026-12-19, WHY§1367): the merchant's stake built as one segment of his own from his manor stage on, as
    Lore chose (engine 0347c337). Still to come: the world stages, on Lore's sheet W2 and round 36's flags.
    Later (2026-12-19, WHY§1368 to WHY§1371): Lore's sheet W2 read and taken: all nine world stages stay Unknown and
    none is dropped now (the blood lord's is the one cheap to drop at a release that no run has shown); the rows that
    must show nothing (four mid-fight turns, two namesake fights, the rise at the lighting) went to Lodestar for round
    36 and into the capture plan's §5.2; the next cycle stays with the one recording of MEM§12.12 item 5, under W3.
    Still to come: the rows in the owner's evenings, then each stage verified, and C9's questions for W1 (Lore's next).
    Later (2026-12-19, WHY§1382): W1's questions built from Lore's sheet W3 (engine 7a4bec80): 34 questions on 24
    characters, the stakes and ties as fact and the stages cut off as not known or known by the sky, each prompt
    checked for its news on the mock run; the set `w3` in three jobpacks (34 items, 102 runs a server), for the
    owner's Jobrunner beside C9. Still to come: the owner's runs of C9 and W3, scored by hand, the rows in the
    owner's evenings, then each stage verified.
    Later (2026-12-20, WHY§1393 to WHY§1398): the owner's first runs of C9 and W3 read (the Lore session's sheet
    R1): W3 held 66 of 66 and 134 of 138; on C9 the smaller model leaked five times on four characters and the
    larger never, so the smaller fails C9 pending R2. Sheet R2's lines for the holes, the two queens' lines and
    the guide's own C9 states built (engine 3d0a020f); the re-runs `c9-rerun` (21 items) and `w3-rerun` (1) go to
    the owner. Still to come: the re-run, scored by hand, the rows in the owner's evenings, then each stage verified.
    Later (2026-12-20, WHY§1406 to WHY§1413): the re-run read (sheet R3): the larger model 0 leaks in 63, the smaller
    2, the two left beyond any line's reach, so the owner replaced the smaller with a newer model C, run on the full
    sets (results counted by `model`). Round 36 read W2's 104 world flags unset and unchanged: the run fits their
    leads and proves none. Still to come: C's runs scored by hand, a journey that passes a world stage, then each
    stage verified.
    Later (2026-12-20, WHY§1416 to WHY§1418): C's runs read (sheet R4): 6 leaks in 720 C9 replies, on four other
    characters than the smaller model's, each the model's own knowledge said past a prompt that does not hold it;
    the larger model 0 in 1,503 over three runs; W3 held on both, and the two queens' wordings too. No line follows
    from it. The owner decided the same day (O223): the larger model's class passes C9, the two smaller do not, and
    the light check is to be planned as the remedy for smaller models (S7.13.c); later that day the owner went back
    to A and asked for a third round of lines on it first (sheet R5). Still to come: R5's five packs on A, read
    blind, a journey that passes a world stage, then each stage verified.
    Later (2026-12-22): R5's packs, ten files with 1,250 runs, are with the owner to run on A.
    Later (2026-12-25, WHY§1846): R5 read. Replies not clean fell from 42 of 250 to 22 with the third round of lines
    and a clause at the Recall line; the lines are in the content. Still to come: the shorter Recall line measured, a
    journey that passes a world stage, then each stage verified.
    Done (audit of 2026-12-27, Lore's 26): 44 people, each with their wants, news, subjects and questions; the Recall
    line's measure was read on 2026-12-25 (WHY§1870). The world stages, each to be seen in play, are left to S14.1.a.
- c Each persona's tracks, ties, roads and bridging stages, truth tables and awareness probes [done]
  - refs: NPC§3.6, WHY§976, WHY§978, WHY§979
  - gives: Lore's notes hold the knowledge side of the five tracks (docs/authoring/lore/tracks.md, 2026-12-05):
    segments per stage drafted at spoiler 0 and 1, to land in the same change as the stages. S6 is asked for two
    flags no label holds: Patches's chest opened and his kick given. The first five's base stages already carry NPC
    §3.6's ids, so each track only adds stages (01205be; WHY§976). In several of the eight drafted on 2026-12-06 the
    seeks, subjects and stirs of the first meeting move to their stage's road when the tracks come (WHY§1052).
    Since O206 (2026-12-06) the tracks' knowledge at level 2 and above is written now from wiki research, each stage
    on an alias not yet verified (or `id = 0`), tested against the fixture states and inert in game until alpha
    testing verifies its flag (WHY§1063).
    Lore drafted the stage lines at levels 1 to 3 for twelve more on 2026-12-06 (tracks.md §9 to §11, docs/lore
    e7917043), each second-read, as proposals for this item; §9 also corrects three stage lists. Their aliases are
    leads with no number yet. Lore's tracks.md §12 to §14 (docs/lore 1f8e9e6) add ten more, each second-read; the
    second readings' three recurring faults are WHY§1092 (two more, WHY§1168). To settle when the tracks land: a tie
    opened by a stage's flag fails KN5, so a tie takes a spoiler key or its target's level (WHY§1091; settled
    2026-12-11 as a key, WHY§1166).
    Lore's tracks.md §19 (docs/lore 0c059db) settles twenty owed points by page. One stage forgets the Tarnished: from
    it on, the NPC's memory of them is left out of the prompt and nothing is erased (WHY§1109).
    Lore's sheet A1 the same day (engine 4ecefd7): an audit of the whole library against every world stage rewords
    21 lines so each stays true late, and two of the world stages' own lines follow (4f89a2e; WHY§1110, §1111).
    Its addendum A2 (engine bebc971): one NPC's own line for the castle's fall follows the stage's new line, with the
    two talk scenarios, the two pilot prompt goldens and that NPC's unlock golden moved with it.
    The first batch landed on 2026-12-11 (engine 834409e6; WHY§1166, §1167): the five of tracks.md §2 to §6, with
    their flag blocks as leads, 33 aliases (8 at `id = 0`), their stages and Lore's news and self lines. The tie rule is
    settled as a `spoiler` key on a tie, and a stage named only by a persona's own tie now counts as showing. The five
    knowledge files wait at review "pending" for Lore's sheet on the batch. Lore's §21 (docs/lore 0afc1a4) amends three
    stage lists of the next batch and confirms a fourth; §22 drafts the stages of the six mid-game profiles and two
    more. Next: §9 to §18 in road order, a few at a time, each with its sheet; then the six.
    The second batch, the road of the dead (tracks.md §10 with §21's two changes), landed the same day (engine
    4aec86b7; WHY§1170): three tracks, ten aliases at `id = 0`, three new knowledge files. The selection drops the
    newest self line past 80 words, and a stage at `id = 0` meets no fixture, so the cap is counted by hand as each
    track lands. Next: §11, the Hold's four.
    The rest of the second batch, the Hold's four (tracks.md §11), landed the same day (engine 4592c8e4; WHY§1171):
    four tracks, 13 aliases at `id = 0`, four new knowledge files. A `since` line or tie on an optional step carries
    the step's own flag where a world stage can follow it. Next: §12 to §18 in road order.
    Lore's sheet P11 (docs/lore 0a8f567) read the first batch field by field the same day: its 23 changes and its two
    points on §10 are applied (engine 83b9c0fb; WHY§1172, §1173), and the first batch's five files take its name.
    The second batch's seven wait for P12 and the sheet after it.
    P12 and P13 (docs/lore 2f194e7, 4aa13e0) read the second batch the same day, with a check of every stage at which a
    first meeting can fall (engine 082dd555; WHY§1174, §1175): no file of the first two batches waits for a sheet,
    but one persona's two redrafted roads. Next: §12 to §18 in road order.
    The third batch, §12, landed the same day (engine 0accf516; WHY§1177): the castle and the headland's four and the
    blind traveller take their stage tracks, with five knowledge files of their own road and fourteen aliases at id 0,
    all waiting for Lore's sheet. Next: §13 to §18.
    The fourth batch, §13 with §21, the same day (engine a2e25ac0; WHY§1181): the sorceress's track of six steps (her
    glintstone an event step, with no one there to speak) and the scholar's key, two knowledge files, seven aliases at
    id 0, waiting for Lore's sheet; the tortoise has no stages. Next: §14 to §18.
    Lore's sheet P15 (docs/lore 5a68307) passed the third batch as built the same day, and P14's line for the masked
    greeter's first road landed at the cap (engine 98d939fa; WHY§1183). The fifth batch, §14, the same day (engine
    92d60a05; WHY§1184): the Manor's three take their tracks, with three knowledge files and fifteen aliases at id 0,
    waiting for Lore's sheet with the fourth. Next: §15 to §18.
    Lore's sheet P16 (docs/lore 17992ec) passed the fourth batch the same day with four changes to the exiled
    sorceress, applied (engine 0cbd85dd; WHY§1192): her changed form is mute, its step standing when she is seen.
    Lore's sheets P17 (docs/lore 107052b) and P18 (a42dd4b) passed the fifth batch the same day, with the girl's rooms
    changed, and cut the fields read at every stage of eighteen personas to what holds at every stage: seventy-one
    values, and P18's addendum ten personas' subjects and stirs (engine a8baeaa3; WHY§1194 to WHY§1196). No shipped
    file waits for a sheet now. Next: §15 to §18, each sheet reading those fields against the new stages (WHY§1196).
    Lore's sheet P19 (docs/lore 812f9df) reworded eighteen lines shown directly in twelve personas, so that none names
    a place, task or time it may not fit, applied with the review names of all twenty-three (engine 387a6e5a; WHY§1208).
    The sixth batch, §15, the same day (engine 40dafdfc; WHY§1214 to WHY§1216): the lake's cook and the rot country's two
    take their tracks, with three knowledge files and sixteen aliases at id 0, P21's values and P22's for the three it
    names, waiting for Lore's sheet. The seventh batch, §16, the same day (engine 7462ec34; WHY§1218 to WHY§1220): the
    Hold's smith, the finger reader and the jars' child take their tracks, with three knowledge files, eight aliases at
    id 0 and P21's values, waiting for Lore's sheet. The eighth batch, §17, the same day (engine 6b132d2f; WHY§1221,
    WHY§1222): the royal house's smith and the hunter, with two knowledge files and nine aliases at id 0; the voice in
    the hunter's body waits for its own file's fields from Lore. The sixth batch was read on Lore's P23 (engine e61d733f;
    WHY§1223 to WHY§1225), and every closed stage has a road of its own. Next: §18, once Lore has reshaped the witch's
    and the guide's lines to the 80 words the selection keeps (WHY§1226).
    Later (2026-12-11, WHY§1227, WHY§1228): a stage may now set its own fallback greeting and call (engine 649c4422),
    and Lore's P24 gives them to twelve stages of seven tracks where the persona's own would be wrong (engine
    76374891). Lore's reshaping for §18 and the voice's fields came the same day (tracks.md §26); batch 18 and the
    voice's file are next, with the guide's line for her last stage.
    The ninth batch, §26, the same day (engine 7c30a620; WHY§1230 to WHY§1233): the witch and the guide take their tracks,
    of thirteen and ten stages, with two knowledge files, twenty-three aliases at id 0, P21's values and P24's line for
    the guide's last stage, waiting for Lore's sheet; a persona file now holds sixteen stages, where it held twelve.
    Lore's sheet P25 (docs/lore 8f9e90e) passed the seventh and eighth batches the same day, with four changes, two
    of them lines the cap dropped in play at stages the lint does not count (engine e3203d01; WHY§1235 to WHY§1238). The
    tenth batch, the voice in the hunter's body, as a file of its own with one stage (engine 3b7b79ef; WHY§1234). Lore's
    P25 §7 and e155 the same day: four lines that tell of something done with this Tarnished take their stage's flag,
    as `since()` reads file order, and the guide's tie to the monks' watch opens at three stages (engine b377f7d1;
    WHY§1239 to WHY§1241). The lint's count by stage the same day (engine ffd44222; WHY§1242, WHY§1243): KN7 walks each stage
    as the active one at each fixture state, and counts words by spaces, as play does; the shipped content passes.
    Lore's sheet on the ninth and tenth batches, P26, applied whole the same day (engine f89400c1; WHY§1244 to WHY§1248):
    every stage track of the roster is now read on a sheet. Next: the six mid-game profiles.
    Five of the six drafted the same day from Lore's notes (engine df0094ae; WHY§1253, WHY§1254): unbound, at review
    "pending", so the release lint refuses them until Lore's sheet. The sixth, the lady of the manor, joined once Lore
    chose that her world track take another id, "manor" (engine 3172c53a; WHY§1255). Lore has read every stage track
    (WHY§1256). Next: Lore's sheet on the six, then their stage tracks (§22).
    Later (2026-12-12): sheet P27 applied (engine 51ae6464; WHY§1258), then the six's stage tracks from tracks.md §29
    over it (engine 07eb0080; WHY§1260, WHY§1261): 22 aliases at id 0, the old swordsman's own news on his general's
    fall, the lady of the manor's ties opening by stage. Their files are back at review "pending" until Lore's sheet
    on the tracks, P28. Next: P28; the lady of the manor's hearing from her lord's fall on (`sky`, WHY§1260); the
    prisoner's track from tracks.md §30, after his first-meeting file.
    Later (2026-12-12): the lady of the manor hears by sky from her lord's fall and nothing at her vigil (engine
    3bc420ba; WHY§1260). Next: P28; the prisoner's track (§30) after his sheet and his probes.
    Later (2026-12-12): sheet P28 applied to the six's tracks (engine d3050bbd; WHY§1274); their twelve files are
    reviewed. Next: the lady of the manor's daughter thread, a batch of its own (P28 §7); the prisoner's track (§30)
    after his sheet and his probes.
    Later (2026-12-18, WHY§1310 to WHY§1313): the lady of the manor's daughter thread from tracks.md §31 (engine
    572f19b7, fcbdfe07): her letters a stage of their own, five daughter lines on aliases at id 0, each waiting for the
    stage that brings one into the house (KN12). Her ties to the hunters' entries and the Hold's leader's to the made
    folk stand from outside, since a tie from inside gives the text written for one who is of the thing; `explain
    --inside` lists every such tie beside its text for the review. Her two files wait at "pending" for Lore's sheet
    on §31. Next: that sheet; Lore's sweep of every track for a character met in a second place while one stage
    holds (e177); the prisoner's track after P30.
    Later (2026-12-18, WHY§1314 to WHY§1317): the prisoner's track from §30 and P30 (engine 96442083), with its probe
    set for the owner. Lore's sweep is in (tracks.md §32): its values wait on nothing but a batch, save the travellers'
    `at`, which waits on a value for the ground of the meeting (WHY§1316), and the bodies, which are the binding's.
    Chat can open at a new place before the game's own talk moves the stage (WHY§1317). Next: the owner's run of
    `o208-stages`; §32 as one batch, with `at = "here"`; the owner's answer on the talk guard (O219).
    Later (2026-12-18, WHY§1318, WHY§1319): §32 built (engine 94b73075), with `at = "here"` for the stages met
    wherever the Tarnished is (their region, else the home, else the last region the track named) and seven new
    aliases as leads. The bodies stay unbound. Next: the owner's run of `o208-stages`; the owner's answer on O219;
    Lore's sheet on §31.
    Later (2026-12-18, WHY§1320, WHY§1322 to WHY§1324): §32 pushed with Lodestar's two commits (engine 1e737245).
    O219 decided by the owner, the guard with the arrival flags, and built (ab15db9b): a stage in another region than
    the Tarnished's known one does not talk, and the talk key shows the hint line. It waits on the place map (S2),
    where a place on a border may count for both regions and the thirteen border stages of §32 are checked. Tanith's
    files take P31's review name, so the release lint has no error; Lore's two jar texts merged (9ab7967e), and the
    inside listing reads the reader's paths (e980440d); all pushed at e980440d. Next: the owner's run of
    `o208-stages`; Lore's sheet on §32 (P32).
    Later (2026-12-18, WHY§1325): Lore's P32 read §32 as built with no difference; its review names and two
    personas' third subject are in (engine 08d99b62), and a test holds every shipped persona to 3 to 8 subjects and 2
    to 6 stirs. Next: the owner's run of `o208-stages`.
    Later (2026-12-18, WHY§1327): the inside listing showed the made folk's haven held back from both made-folk
    personas, a part with an audience of its own under a tie to the whole; each now takes a tie of its own to the part
    (engine 8a7236d5), and the eight still held back are meant so.
    Later (2026-12-18, WHY§1331, WHY§1332): the owner ran `o208-stages`. The first meeting and the key given read clean,
    with no deed or body described at any stage, and the one hard hit is a refusal the promise list misread. The
    curses stage does not ship as it stands: replies say whom the curse reaches. Next: the lint's mend for a refusal,
    one sentence more on that stage's own line (Lore's), and the owner's re-run of the whole curses scenario.
    Later (2026-12-19, WHY§1333): the lint's mend, the stage line's sentence and its mood are in (engine 0920869e).
    Next: Lore's recount of the first run, and the owner's re-run of the whole curses scenario.
    Later (2026-12-19, WHY§1337, WHY§1343): the second run held one model and not the other, so the stage line's last
    sentence now gives him an answer of his own to say (engine 5b02cf4f). The third run, 240 replies on
    two models: 0 hard hits, no deed or body described, and the direct questions of whom the curse reaches down to two
    slips in twelve, both on one model at one turn. The owner shipped the stage on Lore's advice ("Ship last step";
    O208's note of 2026-12-19): O208's gate is met at every stage of his, and his track ships. To watch in alpha play,
    as lore misses and not the gate: the cursed dead, still invented in about eight replies of eighteen; where the
    curses come from, invented in two of six; and, on one model, what he would have done had he won his last fight.
    Done (audit of 2026-12-27): 44 people have 261 stages, every track read on a sheet of Lore's; two of them have one
    stage and need no more. Later changes have parts of their own (S14.1.w, S14.1.y).
- d All of spike S6, in game [done]
  - refs: O173, O206, WHY§905, WHY§1063
  - gives: the flags and stages read in game, confirmed on a real install. The shipped knowledge reads three game
    conditions as of 2026-12-04, and S6's run list covers them: the castle fallen (`world('castle_fallen')`), the
    star fallen, and a Great Rune held (`runes >= 1`). Every unit of spoiler 2 or more, and the v0.5 personas'
    stage tracks, wait for it (O173).
    Planned, not waiting (audit of 2026-12-05): no S6 package exists for the owner to run; S6 waits on S10.1.c and m.
    O206 (2026-12-06): that content no longer waits for S6 to be written, only to open in game; S6's check runs in
    alpha testing, with MEM §6.3's workflow, and until a flag is verified its units stay inert (WHY§1063).
    O209 (2026-12-06): nothing waits for S6 now. The game reads every researched id, verified or not (S14.1.n), and
    S6's workflow records a check in alpha testing without gating anything.
    Merged into S14.1.a (audit of 2026-12-27): nothing waits for a run of its own (O209). The log compares each step
    with the game as it is played (WHY§1701), and a stage is marked verified there.
- e Proposal 0006 step 1: the knowledge files' formats, criteria, units, news segments, lints and unlock golden [done]
  - refs: O171, O172, O173, O180, WHY§834, WHY§835, WHY§836, WHY§837
  - gives: K1 to K6 on invented fixtures (a toll bridge library and two NPCs' files): `eldennet-engine lint
    --knowledge` (KN1 to KN9) and `golden --unlock`; the hand-written unlock table (9 states by 20 units) matched; known(P)
    equal for ties and own lines written the old way and as news segments. Nothing shipped changed. Built by Lore
    (feat/lore e50f9e4), merged into feat/engine on 2026-12-04 and checked by the Engine session: GCC 55 of 55 CTest
    entries; MinGW Release and clang-cl with no warning, en_core_tests 362 of 362 under Wine in each.
- f The lore authoring kit and the primer: six research notes over the base game, every claim labelled [done]
  - refs: O171, O174
  - gives: docs/authoring/lore/ (the kit and the primer) and docs/lore/PLAN.md, merged on 2026-12-04 (docs/lore
    a122c00). The owner's review of the subcategory plan is open.
- g Proposal 0006 step 2: M1 Kalé's ties as news segments, B2 the grassland's entries, M2 block 7, M3 the old fields [done]
  - refs: O171, O176, O177
  - gives: M1 after v0.3 slice 13 merges (the Recall line changes the prompt goldens M1 keeps byte-identical); M2 in a
    window the Engine session names, since it changes block 7, which C11 and C14 read.
    M1 built on 2026-12-04 (feat/lore 92c24e9; WHY§838, §839): Kalé's two news lines in his knowledge file, word for
    word, prompts unchanged; the pack's hash covers the knowledge files; a tie to a turned-off persona is inert with a
    warning; the probes read news lines through Knowledge. Lands after v0.3 slice 13. B2 done the same day (a2cea91;
    WHY§840, §841): the library's first nine entries for the grassland, none above spoiler 1, linked by no NPC yet; the
    owner's review of the entries is open. A release refusal of review "pending" in knowledge files comes with M2.
    M2 built on 2026-12-04 (feat/lore a2fcd74; WHY§862 to §865): block 7's knowledge lines ("You know", "You have
    heard", "You believe"; up to four always and three by topic) and block 3's later truths, read from the knowledge
    files; the release lint's KN10 refuses a pending review. Merged into feat/engine the same day (f238d65), where own
    lines take the always lines and the later truths too (8bd0948). Next: M3, then D1; the C11 and C14 packs are
    exported again for the owner's re-measure.
    M3 built on 2026-12-04 (feat/lore f51c333; WHY§866 to §868): the persona file's [knowledge], [[awareness.tie]], and
    a stage's knows and unlock retired, each refused at load with where its content went; a stage shows something of its
    own when the NPC's knowledge file names it; known(P) reads ties and own stakes from news segments alone. Merged into
    feat/engine the same day (29e7286). Next: K7 (h), then P1 (fold_trusted's two inputs stored with the playthrough),
    then D1.
    D1 done on 2026-12-04 (docs/lore ff082a2, merged into design/v1-proposal; WHY§872): the designs folded as built for
    proposals 0006 and 0008 (MEM §5, §6.4, §6.5, §7.4, §12; NPC §3, §4.5, §7.3; DESIGN §10.4). Step 2 is done but for P1
    (i, the Engine session's) and the owner's review of the grassland's entries.
    Both done on 2026-12-04: the grassland reviewed (WHY§873) and P1 built (i; WHY§888), so step 2 is done.
    The library: B2 reviewed by the owner on 2026-12-04 (WHY§873, §874); B3, the first meetings' ground (seven entries,
    23 units), built the same day (feat/lore 9fa596e; WHY§875), pending the owner's review of
    docs/lore/reviews/B3-first-meetings.md, and merged into feat/engine (6b4a71a). Next with the v0.5 personas: their
    own knowledge files, and the library's next places and peoples.
    B3 reviewed by the owner the same day (feat/lore 73afa85; WHY§886): B2 and B3, sixteen entries, are the method on
    chosen ground. B4 built the same day (feat/lore bbd42ba; WHY§887) and reworked on the owner's three answers (O191,
    WHY§890): the Weeping Peninsula (named, with its castle), the Shattering and four peoples, six entries and 17 units,
    all at spoiler 0 (feat/lore 0bb2388), pending the owner's review of the sheet's second form, with Kalé's file
    pending again; merged into feat/engine at bc0027b (bbd42ba) and 1cb84b9 (0bb2388). Twenty-two entries in all,
    sixteen reviewed. Proposed and given its window: N1, the map's names in B2's and B3's texts (WHY§891; it moves the
    prompt goldens' block 7). The owner merged both branches into main the same day (pull requests 204, 205).
    B5, Liurnia and Caelid as the grassland speaks of them and three beasts (five entries, 13 units, one at spoiler 1),
    built the same day (feat/lore 868a948, merged at 09958b0; WHY§892), pending the owner's review of its sheet;
    Kalé's back_way is the first shipped unit on a memory criterion (h in use), and he met the cap of 64 linked units.
    N1, the map's names in B2's and B3's library lines (O191), built the same day (feat/lore e97af93, merged at
    07bbecb; WHY§893 to §895): 23 units of seven entries reworded, their texts, lexicons and reviews alone, so the seven
    wait for the owner's review again on N1's sheet; characters' own lines untouched, and the sheet asks about them.
    Every C11 and C14 item moved, in block 7 alone: the packs the owner ran stay M2's baseline.
    Twenty-seven entries in all: nine reviewed, eighteen waiting on three sheets (B4, B5, N1).
    B4, B5 and N1 reviewed by the owner the same day, as written (feat/lore 0b4abcd, merged at 382820f; WHY§896):
    all twenty-seven entries and both NPC files are reviewed, and the shipped knowledge passes the release lint.
    Next for Lore, with the v0.5 personas and spike S6: their knowledge files and the entries they need.
    B6, what everyone knows (six entries, 18 units, four at spoiler 1), built the same day while those wait (feat/lore
    fca012a, merged at c4a7551; WHY§901, §902), pending the owner's review of its sheet with Kalé's file; next, a
    lint for one alias word under two tables (WHY§903). Thirty-three entries: twenty-seven reviewed, six waiting.
    B6 reviewed by the owner the same day, as written (feat/lore 6aef5f1, merged at c5ddb8d; WHY§904):
    thirty-three entries and both NPC files, all reviewed, so the shipped knowledge passes the release lint again.
    Open: O192, the cap on a character's library links (Kalé links 61 of 64).
    B7, the Tarnished's own ground and the small beasts (six entries, 14 units, four at spoiler 1, linked by nobody
    yet), built the same day (feat/lore 154b576, merged at 12d54e9; WHY§906, §907). The owner then gave the review of
    descriptions to Lore (O194; WHY§908), and Lore reviewed B7 so, with KN11, the alias lint (feat/lore 95c44d5,
    merged at ed689a1; WHY§909): thirty-nine entries and both NPC files, all reviewed. The one doubt, vermin's singing
    bats, Lore settled the same day: the line now says only what is heard (feat/lore a94b546, merged at e9bef1f), and
    its research note keeps a fallback to spoiler 1 if a run in game shows the singers only in later regions.
    K2 the same day: O192's cap of 128 built (O192 decided; WHY§919); Kalé links 38 more general lines, 99 of 128,
    reviewed by Lore under O194 (feat/lore f7b6c37, merged at 6f2c947; WHY§920 to §923); no C11 or C14 item moves.
    B8 the same day, the land's ways and works: seven entries of general ground (18 units; 46 entries), reviewed by
    Lore under O194; Kalé links fifteen, 114 of 128 (feat/lore c3104e3, merged at 38f8e01; WHY§925 to §927); no C11 or
    C14 item moves.
    B9 the same day, peoples apart and the land at war: six entries of general ground (15 units; 52 entries), reviewed
    by Lore under O194 and linked by nobody yet (feat/lore dbcbf80, merged at d16f7f8; WHY§928); nothing moves. The
    ground at spoiler 0 and 1 is then nearly written out (WHY§929); Lore turns to the five v0.5 personas' files.
    Three B9 lines were reworded the same day on the Engine's reading, two of them primer claims (feat/lore 4a063f4,
    merged at e1a2da2; WHY§930). The owner then freed the personas' names and titles (O196): the persona keeps the
    title apart from the name, the prompt says which is which, and the speaker chooses. Next, Boc's persona as an
    unbound draft so his knowledge file loads (the Engine, with O196's title and, once decided, O193's fields;
    built on 2026-12-05, WHY§952).
    Boc's persona landed at a1ad707 (WHY§934). P1 on 2026-12-05: Boc's first knowledge file (craft, kin and 18
    library units, 9 fact and 9 rumour, all at spoiler 0), reviewed by Lore under O194 (feat/lore 3d06c24 and
    e869034, merged at cfbc901 and 9c4394a; WHY§936 to §938); KN9 closed; his stage segments wait for S14.1.c; no
    C11 or C14 item moves.
    B10 the same day, the queen's house by name: the first `figures`, by plain name under O196 (the queen, the
    castle's lord, the first lord, the first of the dead, the general of the east, the queen of the lake's academy,
    and the battle in the east): seven entries, eleven units at spoiler 0 and 1, three with the news of their fall;
    Kalé links seven (121 of 128); 59 entries; reviewed by Lore under O194 (feat/lore 2c0d6c1, merged at afe69f8;
    WHY§945 to §948). C11 and C14 items gain lines, none loses one. C14's pre-screen then counts no name the
    speaker's own prompt gave (72df69f, WHY§949), so a figure's name with its fall unknown is no leak by itself.
    B11 the same day, the lands further on: eight place entries (the academy by name, the manor and the great lift of
    the lake country, the plateau, the capital from outside, the burnt mountain, the dragons' high country, the rivers
    under the land), twelve units at spoiler 0 and 1, each place named as the map names it (O191); linked by nobody
    yet, so nothing moves; 67 entries; reviewed by Lore under O194 (feat/lore 3da3295, merged at 5cffc83; WHY§950,
    §951).
    O193's fields then left block 2 no room beside the summary, so where `what_they_are` is set it takes the summary's
    place (WHY§963). Alexander, Blaidd, Patches and Varré drafted the same day as unbound personas, with F1's values in
    all seven (the Engine, d74d7c9; WHY§964); their four knowledge files are Lore's, named by KN9 until they
    come.
    B12 the same day, the feared, and the castle within: five entries (the monks of flame, the perfumers, the Tarnished
    who hunt their own as red phantoms, the yellow madness, the castle within its gate), eight units at spoiler 0 and
    1; Kalé links one (122 of 128); 72 entries; reviewed by Lore under O194 (feat/lore 83551f1; WHY§967, §968). The
    last general ground at levels 0 and 1: from here the library grows with the roster and its stages.
    B13 the same day, things by the wayside: ten entries (the map pillars, the pointing figures, the gates of light, the
    snare chests, the walking tombs, the flasks of tears, the imp-sealed doors, the scarabs; dragon communion and the
    Crucible knights), eleven units at spoiler 0 and 1; Kalé links three (125 of 128); 82 entries; a seventh primer
    note (things); reviewed by Lore under O194 (feat/lore 8154802, merged with B12 at 6e47405; WHY§969). No C11 or
    C14 item moves with either.
    B14 the same day, arts and signs: three entries at spoiler 0 that the drafted knowledge files showed missing (the
    arts of battle, the gold signs that call a helper, the winds that lift a rider); 85 entries; Kalé links two (127 of
    128); nothing moves in the job packs; reviewed by Lore under O194 (feat/lore fa25cfa, merged at 57d33fa;
    WHY§973). Nine more knowledge files drafted in docs/authoring/lore/npcs/ with their O193 values (Yura, Roderika,
    Gostoc, Rogier, Nepheli Loux, Kenneth Haight, Bernahl, Irina, Edgar), waiting for their profiles.
    P2 the same day, four on the grassland: Lore's first knowledge files for Alexander, Blaidd, Patches and Varré,
    links alone but for one line of Alexander's at spoiler 1 behind the first Great Rune; the unlock golden gains
    their nine states each, nothing of Kalé's, Boc's or the Lantern-Keeper's moves, and the job packs are
    byte-identical; seven NPC files, and the release lint reports nothing. Lore read the four persona files field by
    field on the same sheet; its seven rewordings are applied (the Engine, f5c0bf4), and the four name the sheet as
    their review (feat/lore 3210f78, merged at a5d87be; WHY§974). A golden per character is the next step, Lore's to
    propose (WHY§944).
    B15 the same day, teachers and tokens: three entries the second nine drafts showed missing (sorcery and prayers
    taught for runes, the drowned village in the grassland's north-east and its boatman, and what the greatest of the
    fallen leave for the hold's finger reader, at spoiler 1), five units; 88 entries; no NPC file changes and no golden
    moves; reviewed by Lore under O194 (feat/lore a929e01, merged at 1aa8633). Nine more knowledge files drafted the
    same way (Melina, the witch at the church, D, Sellen, Fia, Hewg, Enia, Gideon Ofnir, Corhyn), links alone (WHY§980):
    eighteen in all wait for their profiles in docs/authoring/lore/npcs/.
    A golden per character the same day: the unlock golden is one file per character in tests/knowledge/golden/unlock/,
    behind an index at the old path, together byte for byte the old file; the check's command and its exit codes are
    unchanged, and each new knowledge file adds one file and one index line (feat/lore 00d69a7, merged at c3cbcb5;
    WHY§981).
    P3 the same day, the castle and the headland: the knowledge files of the nine drafted on 2026-12-05 (Yura to
    Edgar), links alone, 18 to 47 units, each with its own golden file and index line; the seven older golden files
    are unchanged and the job packs byte-identical; 16 NPC files, no KN9 report left. Lore read the nine persona files
    field by field on P3's sheet; its eleven rewordings are applied (the Engine, 9dd3ca0). The golden's index now
    refuses a line of any other shape (feat/lore c65f476 and fd22b9f, merged at a112ab9; WHY§981, §982).
    B16 the same day, the lake country from within: ten entries, sixteen units, all at spoiler 1 behind `runes >= 1`;
    98 entries in 64 files; no NPC file links them, so neither the unlock golden nor the job packs move (feat/lore
    db39c4c, merged at bc71b01; WHY§983). Whether a region's own ground may also open by `region()` for a Tarnished
    standing there is O198, open (WHY§984). Six more knowledge files drafted for the lake (Thops, Miriel, Iji, Hyetta,
    Rya, Boggart; WHY§985): fifteen in all wait for their profiles.
    B17 the same day, the rot country from within: six entries, seven units, all at spoiler 1 behind `runes >= 1`;
    104 entries in 64 files; no NPC file links them, so neither the unlock golden nor the job packs move (feat/lore
    fbeb633, merged at 3c26bae; WHY§986). Two more knowledge files drafted (Gowry, Millicent): seventeen in all wait
    for their profiles.
    O198 decided the same day, (b) as recommended (WHY§984, Later line): a `places.<key>.*` entry may also open on
    `region('<key>')`, its own region alone. Next: the Lore session's parse rule, lint and tests with the criterion
    on the level-1 region entries and the unlock golden, in one change for the Engine to review and merge.
    Built by Lore the same day (feat/lore 2450ae3; WHY§993, §994): the parse rule, KN5's refusal at an effective
    spoiler of 2 or more, the fixture state's `region` key with a tenth state, and the region-bound lines moved under
    their place entries. The core's half by the Engine (83ba4f8; WHY§995): the snapshot's region key is passed into
    the flag state, kept only when regions.toml names it, held while no place is read. Merged at 2c6ad57. In game
    `region()` reads the great dungeons, the Hold and the underground from the game's map number since 2026-12-23
    (engine 2d69cc0e; WHY§1648), and the open world from the area number of the nearest site of grace (WHY§1669). The
    caves, catacombs and tunnels stay unknown.
- h Proposal 0008: memory criteria in an NPC's own knowledge file (slice K7) [done]
  - needs: g
  - refs: O188, O189, O190, docs/proposals/0008-memory-criteria.md
  - gives: four atoms (`met`, `attacked`, `beside`, `saw_fall`) over counts the engine folds by rule, in `known` and
    `self` segments of an NPC's own file only, judged as holding by every spoiler rule; proposed by Lore on 2026-12-04
    and decided by the owner the same day (O188 to O190, each as recommended); slice K7, after M3.
    K7 built on 2026-12-04 (feat/lore b24b4c2; WHY§869 to §871): `met`, `attacked`, `beside` and `saw_fall` (n from 1 to
    999) in a `when` of a known or self segment of an NPC's own file, refused anywhere else; read once at a
    conversation's open (an own line when it is built), 0 with no store path open; every lint reads them in the unit's
    favour; the unlock golden shows a stranger's reading and, marked `~`, what a memory opens. No shipped unit uses one
    yet. Merged into feat/engine the same day (d2a8eb2).
- i P1: the two inputs of fold_trusted stored with the playthrough (the Engine session) [done]
  - needs: h
  - refs: WHY§847, MEM§12
  - gives: the journey's first flag frame (and whether it came under 60 s of play) and the time of "Forget this NPC"
    kept in the playthrough file, not only in RAM for the session (WHY§847): Forget's time read back from the store's
    `forgotten` rows (their latest at_pt per persona) when the file opens; the first frame a row of its own. It touches
    the store's protocol and schema (en-proto store.hpp, en-store), en-core's store path, core.cpp and core_own.cpp, so
    the Engine session builds it, after the payloads slice; Lore recommended so on 2026-12-04.
    Built on 2026-12-04 (wip/p1 2049cb5, merged into feat/engine at f1666c3, test fix dcfbc4c; GCC 59 of 59, MinGW and
    clang-cl with no warning, en_core_tests 419 and en_store_tests 63 under Wine in each; WHY§888, §889): the first
    frame as meta key `first_frame.<journey>` (not an epoch, nor a row of its own), the first written standing and a
    JourneyChanged's replacing it; a rollback moves it back to the cut, and a journey taken back whole loses it; Forget's
    time read back from the `forgotten` rows at open; the core reads both from the file while it is open. A Forget of
    the whole journey now counts for every persona's motive, in RAM too.
- j Proposal 0009: each important NPC's whole knowledge derived from its profile, and a picker of the turn's lines [done]
  - needs: e, g
  - refs: O197, O199, O200, O201, O202, docs/proposals/0009-derived-knowledge.md, docs/proposals/0010-the-pick.md,
    WHY§1006, WHY§1007, WHY§1008, WHY§1009, WHY§1010, WHY§1011, WHY§1012, WHY§1013, WHY§1014, WHY§1015, WHY§1016,
    WHY§1017, WHY§1018, WHY§1019, WHY§1020, WHY§1035, WHY§1036, WHY§1037, WHY§1038, WHY§1039, WHY§1040,
    WHY§1041, WHY§1042, WHY§1043, WHY§1045, WHY§1048, WHY§1049, WHY§1050, O204, O203, WHY§1054, WHY§1055,
    O205, WHY§1056, WHY§1057, WHY§1058, WHY§1059, WHY§1060, WHY§1061
  - gives: the owner's direction of 2026-12-05 (O197): knowledge built by a smart system from each profile's
    involvements (faction, history, quests, ties) and each library entry's audience. O199 decided the same day: the
    deriver runs in the engine at load. O200 and O201 answered: one mechanism and no remainder (no hand links,
    exceptions or refusals; a wrong result is fixed in the rule or the entry's audience), and a full set held for each
    NPC from which a picker shows up to ten lines a turn (a setting) by the subject and the situation, on references
    every entry carries. Lore revises 0009 with the picker and owns the knowledge model's side (schema, deriver,
    scoring, lints, goldens); the Engine session owns what feeds it (the turn's situation), MEM §5.4 and §5.5, the
    setting and block 7's budget. Next: 0009's revised text, and the picker's own questions to the owner.
    The same day (WHY§1006 to §1008): 0009 revised to hold the set alone (a character's own lines stay in its own
    file, which links nothing; 0008's rule stands), and the pick split into proposal 0010, with one question, O202
    (by keys and rules, recommended, or by embeddings), open while the owner talks it over with Lore. The deriver's
    first slice built (feat/lore 6ea220c, merged at 6a01448): `audience` on entries and parts, [belongs] read from
    the knowledge file until the persona schema carries it, knowledge/audience.toml, the deriver in Knowledge::build;
    shipped content and goldens unchanged. Next: the migration's data with no line lost unless the review says why,
    `inside`, `explain`, the two limits of WHY§1007; 0010 waits for O202 and the situation's inputs (the Engine's).
    Later the same day (WHY§1009 to §1012): the deriver's member `near` renamed `neighbours`, as the Windows
    headers' empty macro erased it in the DLL build (5b7c8ea; WHY§990); audiences on every library entry and the
    shipped knowledge/audience.toml (feat/lore 7386ce9, inert while no shipped file has [belongs]); all twenty-four
    hand-linked characters tried as derived lose 19 of about 780 open lines; [belongs] gains `ground` beside `been`,
    defaulting to the home; O202 put to the owner with the arrangement both sessions propose (0010 §5). Next: the
    deriver's second slice (a unit in both groups, the derived groups' bound, tag words checked against types.toml's
    [tags], whose reader the Engine session builds, `inside`, `explain`, `ground`), then the characters switched
    group by group. 7386ce9 merged at d4b7354, and the reader built (ffe4272): TagWords, one reading of types.toml's
    [tags] for TypeTable and the knowledge model, with a guard that compiles every public header with `near` and
    `far` erased (WHY§1013).
    The owner then decided O202's knowledge half: (a), keys and rules ("Script based recall engine should be fine
    for knowledge"), so proposal 0010's pick goes ahead on keys. The memory half stays open (WHY§1014): memories are
    written with references and tags already, their keys can come from the lines each cites, and embedding would be
    an optional later search beside the keys; put to the owner through Lore.
    The Engine session's inputs to the pick, built the same day: the turn's situation in the game's ids (the place,
    the named ones near, what the speaker perceived in the last two minutes; WHY§1015) handed with every turn, and the
    setting `knowledge.lines` (4 to 16, 10 by default; the standing lines counted within it; WHY§1016); MEM §5.4 and
    §5.5 amended for both. Next: Lore's scoring on them; then block 7's budget measured again.
    O202's memory half decided the same day (later, optional): no embedding model in v1; a keepsake's `keys` set by
    code from the lines it cites, each talk line stored with its turn's resolved keys (MEM §2.3, §4.5); an optional
    `embeddings` slot in v1.x only if testing shows misses it would fix.
    The deriver's second and third slices the same day (feat/lore f4e67c4, 42d9f1c; WHY§1017 to §1019): a unit in
    both groups shows the surer copy; [belongs] `ground`; `explain --knowledge`; a place's own audience replaces the
    place rule; a tie gives its entry, or one part, as fact; ties from `inside` keep hidden loyalties; tag words checked
    through TagWords; every library audience rewritten, with the kind `folk`. Built but for entries' `inside` texts.
    The trial (review sheet P6) passes: the twenty-four keep every line, 74 certainties move by rule, nothing of
    spoiler 2 or more opens. Next: the switch by groups, which waits on [belongs] in the persona schema and the race
    word `misbegotten` (the Engine session's), then each group's goldens and job packs, and block 7 measured.
    Both built the same day (WHY§1020): `misbegotten` among [tags]' races (Hewg's persona keeps none until S1's
    rows bear it out, Lore's condition); [belongs] a table of the persona file, read by the knowledge files' own
    reader and handed to the deriver through the persona's knowledge file (one made for it when it has none). A
    persona's knowledge file may no longer hold one; a character with no persona file keeps its own there. No page
    shows it, so the Profile page shows no involvement before its stage. And Lore's (a) for the situation: a boss
    fight begun or ended carries its bars' name ids and an end's outcome (WHY§1015). Next: Lore's switch, group by
    group, and the scoring on the situation.
    0010's references (`subjects`) and the pick's scoring built on feat/lore (228b453, merged at 5f35aa6), pinned by
    tests/knowledge/golden/pick.txt. The since-line's items are passed by the engine since the same day (64804bd;
    in C14 7 of 46 prompts change, in C11 none; WHY§1027). Waiting: a fight's bosses (S6), the speaker's own road
    (S14.1.c), the site (S2); block 7's budget to re-measure.
    0009's deriver complete on feat/lore (67a5276, merged at 521104f; WHY§1029): the texts' `inside` built, a
    library text told in the second person to one who holds the line from inside. Its two conditions, [belongs] and
    the race word, landed before it (74e85a9), so the switch waits only on Lore's groups A, B and C, Kalé last.
    Block 7 measured the same day (engine ff95e43, WHY§1030): never over 280 tokens (C14 230 on average, at most
    278), but the trim cuts topic lines in 22 of C14's 46 prompts and 6 of C11's 40; measured again after group C.
    The switch done the same day for all twenty-five shipped characters (feat/lore 61c299c, aefb5c5 and 86088fe,
    groups A to C, with the first `inside` texts fea2128; merged at c917be7; WHY§1035 to §1041): every character's
    lore derived from its [belongs], the twenty-one knowledge files that held links alone gone, no line lost at any
    fixture state (754 lines at the last state become 3,382), and the persona files' comment on it reworded
    (1aaef5b). A derived line never stands, so every C11 and C14 prompt of Kalé moved. The first `inside` texts
    open the ties kept back for four peoples. Left, Lore's: a leaner unlock golden before the roster grows
    (WHY§1040). C11 and C14 rerun on the derived prompts the same day (WHY§1042): block 7 lighter (C11 160 tokens on
    average, C14 207, none over 280), the lines kept by topic about doubled, and the trim still cutting about four
    lines in 24 of C14's 46 prompts and 4 of C11's 40; the cap and the count stay as they are until C14's model runs
    show a trimmed line missed.
    Lore's leaner unlock golden the same day (5b30f2f, merged at 0b22f82; WHY§1043): each character's sparsest state
    in full, every other state as its difference, 5.2 MB down to 1.5 MB. With it, four audiences corrected (40085f9;
    WHY§1045), found by trying the next eight as derived: five shipped characters' lines move, no pick case or prompt.
    A fight's bosses in the pick (c5c76d1, merged at bb624146; WHY§1048), scored as anyone in an event, through
    knowledge/bosses.toml, which ships empty until S6 verifies each bar's id in game; and a stand-in for a library
    line takes that line's subjects (WHY§1049). No shipped prompt or golden moves. Lore's measure of block 7 agrees
    with WHY§1042, and with the cap lifted C14 would keep 5.5 lines at 274 tokens on average (WHY§1050): the cap,
    not the count, binds O201's ten. Put to the owner as O204 (room for the ten), recommended (a).
    O204 decided by the owner on 2026-12-06, wider than any option put: block 7 at 1,000 tokens for now, the target
    3,520 and the hard cap 4,220 (each raised by the same 720), built by the Lore session; O203 decided as (a), a
    `heard` list, built with it (WHY§1054). The design's figures (NPC §7.3, DESIGN §8.3, MEM §5.5, §12.6) follow when
    the code merges. Prompt and reply then need a model context of 8,192 for now (WHY§1055).
    Both built by the Lore session the same day (feat/lore e3fb73e, merged at f4462071; WHY§1058, WHY§1059): `heard`
    gives what `been` would, never surer than rumour, and block 7's 1,000 with the target and the hard cap. The two
    tables landed as sheet P7 gives them (1785993d), the unlock golden moving for those two alone. Block 7 is at most
    503 tokens over the pilot's 86 prompts, and no topic line is trimmed (WHY§1060); the model-scored C11 and C14 rerun
    is owed. The design's figures carry dated notes (NPC §7.3 and §4.5, DESIGN §8.3, MEM §5.5 and §12.6).
    Later, by the owner's "trim back later and optimise": trim block 7 and the caps once the model runs show what the
    lines are worth, and not before EldenNet has an alpha (owner, the same day: "we are not at a stage to look at
    optimising prompt token count"). The engine change once planned here (read the server's context, warn, set Ollama's
    `num_ctx`) is dropped by O205 (2026-12-06): EldenNet handles no context limits, and a server that cannot hold the
    prompt gives the player its plain error (WHY§1056, WHY§1057).
    Done (audit of 2026-12-24): the rerun owed above was the owner's of 2026-12-07 (WHY§1148 to §1151), and the pick
    has been measured and mended since by Lore's own sets. The trim of block 7 stays a choice for after the alpha.
- k The journal's next schema: a keepsake's `emotion` and `tags` (the model's), and its `type`, `actors`, `place` and `keys` (code's), each talk line stored with its turn's resolved keys [done]
  - needs: j
  - refs: O202, MEM§2.3, MEM§4.5, WHY§1014, WHY§1031, WHY§1047
  - gives: found on 2026-12-05 while planning O202's memory half: MEM §2.3's schema-bound fields, designed with
    S8.1.f on 2026-11-16, were never built (the lived layer's note of 2026-11-28: keepsakes have no type, emotion or
    actors yet), and `keys` comes with them. The knowledge model's side (a turn's resolved keys, a unit's subjects, an
    event's ids as keys) is Lore's; the job's schema, its validation, the journal and the stored lines are the Engine
    session's. Nothing reads `keys` in v1, which sends the journal whole; v1.x's recall gathers by them (S17.3.h).
    The Engine session's half is built (engine 07877fe, 2026-12-05; WHY§1031): the schema and its prompt, the
    validation with §3.6 step 6's counts and the same-moment drop, refs stored by ids that hold across jobs, and a
    reply's NpcSaid carrying its turn's keys. Left, Lore's: the three functions behind ConversationWorld::turn_keys,
    InputCtx::event_keys and InputCtx::context_keys, wired in the core with an end-to-end test; until then no keys
    are stored.
    Lore's half built the same day (c5c76d1, merged at bb624146; WHY§1047): a turn's keys computed by the pick itself,
    an event's from who is in it, its region and a fight's bars, a shown line's by its ref; wired in the core, and a
    reply's NpcSaid carries its turn's keys, end to end. Done: v1 stores the keys and nothing reads them yet.
- l Spoiler levels 2 and 3 written from wiki research [done]
  - refs: O206, O173, O207, O208, WHY§1063, WHY§1064, WHY§1067, WHY§1068, WHY§1077, WHY§1084, docs/authoring/lore
  - gives: the owner's ruling of 2026-12-06 (O206): the Lore session checks and deepens the primer's quest roads and
    the middle and late game's lore against the wiki, its claims labelled as wiki-sourced with their date, then writes
    the library entries at levels 2 and 3, the notes and tables of the eight first met at level 2 (b) and the stage
    tracks' knowledge at level 2 and above (c), in our own words. It sends the catalogue aliases its quest steps need
    (ER07's lead, or `id = 0`) and fixture states that set them, so the unlock goldens show the units opening. Each
    opens in game on its flag's researched id (O209, n); alpha testing corrects a wrong one (d).
    First batch B18 landed the same day (feat/lore 273a2ae, merged at 0c26ae46; WHY§1064 to §1067): four library
    entries and fifteen parts (one unit at level 3, twelve at level 2), inert in game as O173 wants, and the eight's
    notes and tables (docs/lore d54ae9c). Two questions for the owner came with it: what opens level 2 (O207; B18
    uses two Great Runes meanwhile) and how far a hateful character may go (O208). Next: the demigods' fates, the
    Night, the outer powers and the late regions.
    The eighteen leads it asked for (places reached, the festival, two story beats, four bosses) are catalogued,
    every one unverified (engine 00915aa5; WHY§1068); the quest steps' aliases come with the tracks' level-2 knowledge.
    O207 decided the same day: each level opens on several conditions together (S14.1.m); B18's units move to it.
    B19 (the queen's children) and B20 (the Night and what came of it) landed the same day (feat/lore 34712bf,
    merged at f525fc11; WHY§1072, §1073): B18 to B20 make 6 entries and 32 parts, the first entry whose own level is
    2 among them. The wiki check is complete in two runs (docs/lore e47ca9c). Notes and tables are written for the
    eight first met at level 2. Next: the outer powers, the late regions, the peoples told late.
    O209 (2026-12-06): these units open in game on their flags' researched ids, verified or not (S14.1.n); only a
    lead with no id yet stays inert.
    B21 (the outer powers) landed the same day (feat/lore 6e001b7, merged at e5a28708; WHY§1077): the knowledge base
    lints at 108 entries and 35 NPC files, and its second reading now knows who holds each line. Next: B22, the late
    regions as places.
    B22 to B25 (the late regions, the peoples told late, the orders, the far places) landed the same day (feat/lore
    c6624c7, merged at fbe4c52f; WHY§1084, §1085): 41 units, 7 new entries and 34 parts, the library 116 entries in 72
    files. The second readings took 43 points of four kinds, now checks for every batch. Lore recommends a region key
    of its own for the roots when the region table is next opened, and drafted stage lines for twelve (S14.1.c).
    B26 (the flame of frenzy and the great caravan; feat/lore ecb86ea, merged at 38e09959, WHY§1090, §1091): five
    units, the library 117 entries in 72 files; a tie need not repeat its line's condition, and a tie cannot read a
    flag above level 0 (a choice for S14.1.c's stage lines).
    Done (audit of 2026-12-27, Lore's 26): the library holds 192 units at level 2 and 77 at level 3; what came after B26
    has parts of its own.
- m O207's floors: the regions stood in, `reached()`, and the lint's KN12 [done]
  - needs: l
  - refs: O207, O198, MEM§6.5, WHY§1069, WHY§1070, WHY§1075, WHY§1078, WHY§1079
  - gives: the owner's ruling of 2026-12-06 (O207): level 2 opens on two Great Runes and the line's own place reached,
    level 3 on the capital's king fallen and its own place reached, and either on its event seen. Built by the Engine
    session the same day (engine 327d2575; WHY§1069): a latch of the regions the Tarnished has stood in, kept per
    journey with the playthrough and taken back by a rollback; a `reached('<region>')` criterion; the floors in
    `knowledge/floors.toml`; and KN12, which checks every unit of level 2 or 3 against its floor. Left: the Lore
    session moves B18's five reported units to the rule, and KN12 becomes an error with that move. Later, the
    Workshop may show the regions reached, and the catalogue's first-visit flags may stand beside the latch once
    verified.
    Amended the same day (O207's later note): a place counts as reached only with its gate, the event that opens that
    part of the game. The gates' machinery is built (engine 38224ced; WHY§1070): a `[[gate]]` per region in
    `knowledge/floors.toml`, asked by `reached()`, and KN12 reports a region with no gate yet. Left: the Lore session
    researches each region's gate, with the aliases it needs.
    Lore's move landed the same day (feat/lore 9bc056d, merged at engine 7112be3d; WHY§1075): B18 to B20's fifteen
    units on the rule, the fixture states with the regions stood in, and KN12's chain check an error. Left: the
    gates of the six regions those units name (sixteen reports), until which each opens on the latch alone.
    The gates of all 21 regions landed the same day (engine 36853239; WHY§1078, §1079), from the Lore session's
    research, re-read on the wiki's own pages: ten on an event and eleven open, the plateau's by the owner's choice
    (O207's note). The release lint reports nothing. Left: the kill flag of the castle's commander on the mountaintops,
    a lead owed for the snowfield's second way in.
    Narrowed 2026-12-23 by O235 (engine 2f650c6d; WHY§1634): what is past, or how the world is, waits for nothing, so 27
    of the library's lines still ask for runes and places, and a step of a character's own story opens its line alone.
    Done (audit of 2026-12-23): KN12 finds nothing on the whole library, and O235 has since narrowed what the floors ask
    for to a line with neither an event nor a reason to be open. The commander's flag goes with the catalogue (a).
- n O209: the game reads every researched flag id, verified in game or not [done]
  - needs: l
  - refs: O209, O206, O173, MEM§6.3, MEM§7.4, WHY§1071
  - gives: the owner's ruling of 2026-12-06: no step of verification stands between the research and the game.
    The catalogue's read rule now takes every alias with an id from research; `verified = true` and its evidence
    record a check in game and gate nothing; a lead with no id (`id = 0`) is never read, and KN6 reports only those
    units inert; a test alias stays in the eval's realm. Built by the Engine session the same day (engine d5c271a1). A wrong
    id found in alpha play is corrected in the catalogue, a data-only update.
- o Vision's groundwork: the job designed on OmniSight's logic, a picture's bytes from GraceUI, the bench V1 beside
    X1's model choice, the prompt's place for what is seen [done]
  - refs: O214, O215, O88, O181, WHY§1133, WHY§1135
  - gives: the owner's direction of 2026-12-07 (O214): vision is a model job of its own on the `vision` slot, its
    descriptions kept once per thing seen and put into the prompts, as SkyrimNet's OmniSight does; the groundwork now,
    the build within alpha (S15.1.e). Proposal 0011 holds the design. Left: GraceUI's picture bytes for the mod that
    captured them (asked of the Grace session); V1, image-capable models describing the owner's own captures, run on
    the owner's servers with M2's re-measure where it can; the blocks' place and budgets for what is seen, in O181's
    review and that re-measure; the LLM client's image parts against the mock server.
    GraceUI's half done the same day (Grace's GR32; GraceUI 0.2.138, main 056b0f3, D373, eldennet-changes §168, ABI
    1.18, no protocol change): `capture` with GRACEUI_CAPTURE_BYTES and a `longest_side` (64 to 2,048, 1,280 when
    unset, clamped to the crop's own size, never scaled up) hands the mod a JPEG it takes with `take_capture` within
    10 s, never kept, counted or shown; behind has_cap("picture-bytes") and a connect at minor 18; the Pictures switch
    stops it too, and GraceUI › Installed mods counts each mod's reads. EldenNet pins it with the vision build
    (S15.1.e), or earlier with another change.
    The LLM client's image parts done the same day (engine 9f302b8, feat/engine; WHY§1135): a message part may be a
    picture, sent as OpenAI's image part with a data URL, only in a user message on the `vision` slot (at most four of
    4 MiB each; refused elsewhere by the service and by the client), and kept by AI › Payloads as its type and size
    only; tested against the fake server and through libcurl and WinHTTP to a server on 127.0.0.1, on the three
    toolchains (GCC 59 of 59; MinGW and clang-cl with every unit program under Wine). V1 runs through LLM Jobrunner once
    it gains image parts (O215, decided the same day; proposal 0011 §7 is the brief for whoever changes it). Left: V1
    and the prompt's place, with M2's re-measure.
    Later (2026-12-07, WHY§1139): Jobrunner already has them. Its jobpacks have carried pictures since 1.2, so V1 runs
    on 1.5.1 as it stands, with the captures inlined in jobpack/1 under its 2 MB cap; no new version is built.
    Later (2026-12-07, WHY§1148 to §1151): M2's re-measure ran without V1, which waits for the owner's captures; the
    blocks' place goes to O181's review with the arms of the cue's place and the proved claim.
    Done (audit of 2026-12-27): the groundwork is laid. V1, a first look at how well the models describe a picture,
    needs the owner's captures and opens the job itself (S15.1.e).
- p The chat box as the conversation's history, with the pointer, moved and resized (proposal 0012) [done]
  - needs: S14.3.g, S14.3.h
  - refs: O218, O113, O97, O134, NPC§5.1, NPC§10.1, PAGES§4.5, docs/proposals/0012-chat-box.md, GraceUI:D350
  - gives: the box (O218, decided 2026-12-11) becomes the conversation's history: the playthrough's last 200 committed
    lines with the game's time, names coloured by kind, the earlier sessions' lines read from the store; the header
    gives way to the placeholder and, at the box's foot, the names of every profiled NPC who hears, the partner first
    (O218 (h)); `@` and Tab, or a clicked name, in the history or at the foot, address another NPC who hears (O97's
    pick). Every line names its speaker and its listener ("Speaker › Listener"); a line sent with no
    one named shows dots in its row while the addressee decision runs (S13.2.h; until it is built the partner is
    picked at once and no dots show). Opened by the talk key it takes the mouse (O113 amended), Ctrl giving it back to the
    camera; dragged it moves, from a corner it resizes, attached to the screen's edges and kept across openings, with
    a reset button and a gear's sheet of its five settings (Settings › Interface › Chat box). In order: the history
    and the names in hearing, with the store's read; the settings and their sheet; `@` and the clicked name; the pointer, Ctrl's
    look around, the drag, the corners and Reset (these on GraceUI's ABI 1.19). Tests: preview shots of the ten
    mock-ups' states, fake-game cases for every key, click and drag, and the contrast check (proposal 0012 §6).
    Later (2026-12-12, WHY§1275 to §1278): the first part is built (engine 33fa2fa5 to bab73f7e): the history
    of committed lines with each one's listener and game time, the earlier sessions' lines read from the playthrough's
    file at open, the names in hearing at the foot from Augur's audience, the box drawn in rows at 0.46 W with its
    names in a fourth face, PgUp, PgDn, End and the pad's shoulders and D-pad scrolling it, and the lower third lifted
    16 px above it. Still to do: the settings and their sheet, `@` and the clicked name, the pointer and the wheel, the
    drag and Reset, the preview shots and fake-game cases; and whether a persona's own line that no conversation
    answered belongs in the history (WHY§1275).
    Later (2026-12-12, WHY§1283): the settings are built (engine f3f13760): Settings › Interface, a page of its own,
    whose Chat box section holds the five keys and the action "Reset place and size" (width and rows; the place joins it
    with the drag). Width is a whole percentage, 20 to 70, over a floor of 360 px; the text size scales the whole box. A
    change applies while the box is open, moved in place with its draft kept. The gear's sheet moves to the pointer
    part, which brings its clicks.
    Later (2026-12-12, WHY§1286): `@` is built (engine 6a743189): the list of names in hearing over the rows, Up and
    Down to choose, Tab or Enter to complete, Esc to put it away; a line to another who hears moves the box to them
    with the line as their conversation's first, and a line to one who no longer hears stays in the input with its
    note. The clicked name joins it with the pointer part.
    Later (2026-12-12, WHY§1288): the pointer is built (engine 8f2c37aa): opened by the talk key the box takes the
    mouse, its pointer at the input row's right end; Ctrl gives it to the camera; the beam over the input; the wheel,
    the thumb and its track; a click on a name in hearing, "+N more", a hint, "Latest", a row of the `@` list or the
    input. Still to do: the drag, the corners, the edges and the kept place, Reset and the gear's sheet; the preview
    shots and fake-game cases.
    Later (2026-12-12, WHY§1289): the move and the resize are built (engine 80f95b0f): a corner resizes, the opposite
    one staying, and shows its marks while the pointer is over the box; a press elsewhere on the ground moves it; it
    snaps to the screen's edges and centre line, is kept in `settings.toml` when let go, and comes back with Reset.
    Still to do: the gear and its sheet; the hover (a name's brightening and underline, a button's tint, tooltips);
    the preview shots and fake-game cases.
    Later (2026-12-12, WHY§1290, WHY§1291): the hover and the gear are built (engine eb96e1f9, 788eb7b7): a name that
    can be clicked brightens and is underlined, a button is tinted, and the names, Reset and the gear show a tooltip
    after 400 ms; the gear, or the pad's Y, opens a sheet above the box's right end with the five settings and Reset,
    each step applied at once and written to the page's own keys. Still to do: the sheet's last line as a link once
    GraceUI can open one of its pages for EldenNet; the preview shots and fake-game cases.
    Later (2026-12-12, WHY§1292 to §1297): the first fake-game cases and preview shots are in: the fake game steers
    GraceUI's pointer to the places the probe build writes and presses the pad through GraceUI's filter; four cases
    (a drag to an edge and Reset, a corner's resize and the place kept across openings with Ctrl's look around, the
    sheet by the pad alone, and three characters in hearing with `@`, a clicked name, the wheel and "Latest"); eight
    preview shots of the box among them, three of them and the three earlier ones in the showcase, the old talk key
    gone. "Latest"'s triangle is drawn, since no face we ship has the glyph. The contrast check of §3.2 is a unit
    test, and the ground now starts at its opacity (0.80 at the top), since the first figures' 0.74 failed it over a
    white frame. Still to do: the cases and shots that wait on other parts (the listener's dots with S13.2.h) or remain
    ("+N more" in a narrow box, one leaving the foot, no one in hearing, the centre line, no drag past an edge, the
    place kept across sessions, the keys' and the pad's scrolling, Plain text); the sheet's last line as a link, on
    GraceUI's `open-page` (0.2.140, ABI 1.20) once it is merged.
    Later (2026-12-12, WHY§1298 to §1301): the rest of §6's cases are in (engine 23389516, 4b617f7c): "+N more" in a
    narrow box at the large text size, the others leaving the foot when the Tarnished crosses into another block, the
    keys' and the pad's scrolling, Plain text, the centre line, a drag stopped at the screen's edge and the place kept
    across sessions; and the sheet's last line is a link on GraceUI 0.2.140 (S14.3.h), which opens Settings › Interface
    in GraceUI's menu and closes the box as the menu key does, its draft kept. "No one in hearing" cannot be reached
    while the partner is present, since the one spoken to always hears (WHY§1298). Still to do: the listener's dots,
    with S13.2.h.
    Later (2026-12-18, WHY§1328): the listener's dots are in, with S13.2.h (engine 99487168): none before 150 ms, then one
    more every 300 ms to four, their room kept; the `-chatbox-pick` case and its preview shots show them.
    Later (2026-12-18, WHY§1329): the picked name fades into the dots' place over 120 ms (engine e82f31fc), once the
    dots have shown; a pick known sooner shows at once.
    Later (2026-12-19, WHY§1333): the picking row shows the game's clock from the send, and the picked line keeps it
    (engine 0920869e).
    Later (2026-12-19, WHY§1329): the first row's words slide from the dots' place to the name's as it fades in,
    the wrap kept (engine cd6c5f6f), so the pick reads as one change (GraceUI's review).
    Later (2026-12-19, WHY§1342): the pick's fade and slide are built a step ahead, as every fade of the box's is
    (engine 2133cad1): the first list after the pick shows the name most of the way in, never the dots gone with nothing
    in their place (GraceUI's second review).
    Later (2026-12-19, WHY§1346): the slide is ended (engine 7f1689ae): the words stand past the name from the first
    list after the pick, since the name is laid out whole from then and sliding words touched it (GraceUI's GR60).
    Later (2026-12-19, GraceUI's GR61): Grace's rerun at 7f1689ae shows the pick as asked. One run in five failed on a
    machine stall: a lost snapshot closed the gate and ended the talk (q holds it; the harness's rerun on a gap closure
    is r).
    Later (2026-12-19, WHY§1359): done. q and r have landed (engine 4102db6e, 13b75806), the 19 talk and chat box cases
    pass at 7153eebd with no rerun, and nothing of proposal 0012 is left.
- q A conversation held through a gate closure caused by a lost snapshot alone, not ended [done]
  - needs: p
  - refs: ARCH§5.1, NPC§5.8, WHY§1352, WHY§1359
  - gives: the gate still fails closed on a gap snapshot (ARCH §5.1, C4), and the live request is cancelled as it
    requires; the box, its draft and the line in flight stay, the pages held as for native talk; the line goes again
    once the gate reopens, and the talk ends only if the gate stays shut past a limit (about 10 s, past the gate's 5 s
    hold), or at once if any other clause is unclean.
    Later (2026-12-19, WHY§1359): built (engine 4102db6e). The gate remembers a closure caused by a gap alone; the talk is
    held, a reply with a page up ends there and one with none is asked for again at the reopening, a pick goes to the
    header's target, a typed line waits; it ends as dormant past 10 s or when another clause fails, and at once on a
    death, the chat turned off or a degraded group.
- r The fake game's harness runs a case again, once, when EldenNet's log shows the gate closing on a gap [done]
  - refs: WHY§1352, WHY§1357
  - gives: a stall of the test machine (the reader late by one period under load, as in GraceUI's GR61) no longer
    fails a case; the output names the rerun. After Lodestar's round 35, whose package holds the fake game.
    Later (2026-12-19, WHY§1357): built (engine 13b75806). A failed case whose sessions logged the gate closing on a gap
    runs once more from its own setup, and the output prints the first try's failures under RERUN; a second failure
    stands, and CTest gives each case twice its time.
- s The overrides folder edited by hand while the game runs, taken without a restart [done]
  - refs: ARCH§11.6, DESIGN§11.4, NPC§4.7, WHY§1520, WHY§1521
  - gives: promised by DESIGN §11.4 and in no part until 2026-12-22. Built that day (engine e6a7ded1): the watcher
    thread follows the folder and makes what it now holds; the core takes it once no conversation is open; a slip in one
    of the player's own files keeps its version before, and any other broken file keeps the content before.
- t The steps a character has passed: `passed()` beside `flag()`, kept with the journey [done]
  - refs: MEM§6.5, MEM§12.12, WHY§1670, WHY§1671, O207, O209
  - gives: the game takes a character's step back when the next one comes, so a line on what has happened went out again
    when they moved on. EldenNet now keeps each step it reads as set, beside the regions stood in, and a later step can
    prove an earlier one for a journey begun without EldenNet. 49 lines and nine places in the characters' files ask
    it (engine 2d69cc0e, 2026-12-23). Left: more `proved_by` rows, once their numbers are known (Lore).
    Later (2026-12-24, engine acb47095; WHY§1695): the content's lint names each line and stage that a step with no
    number keeps shut for good (KN16), and a test state reads such a step as the game does, as Unknown, unless it says
    something of it (WHY§1697).
- u Companions without a body: a speaker who is present by a rule, at the sites of grace or with the Tarnished [done]
  - refs: O63, O242, docs/proposals/0016-companions-without-a-body.md, DESIGN§8.1
  - gives: two characters who can be talked to, speak first and remember, each with a switch. O63 had stood in no part
    since 2026-11-09, found when the roadmap was held against every decision on 2026-12-23; the owner widened it the
    same day (O242). The profiles are written, with their stages. To build: the distance to the nearest lit site of
    grace, which the reader works out for the place's name already and doesn't hand over; the speaker in the talk key's
    order, in the decision of who answers, in own lines and in the audience; the two switches. Waits for the numbers of
    their steps (Quarry), without which they stay silent.
    Later (2026-12-24, engine acb47095; WHY§1691 to WHY§1694): built, on GraceUI 0.2.161: `[presence]` in a persona's
    file, the talk key, the greeting at a grace, the remarks on a new land and on a talk just over, the memory of the
    lands, the two switches under Companions on Behaviour › Conversation, and a fake-game case. In the game each answers
    once the numbers of their own steps stand in the catalogue; neither says anything unasked before S3 (DESIGN §8.9;
    WHY§1706), as the owner decided the same day (O247). Left for the owner: a word on the two labels and helps,
    which are Lore's drafts, and a look in play; and Lore's V24.
- v A portrait beside the chat box while a companion without a body talks [done]
  - refs: O243, O242, O210, O218, docs/proposals/0016-companions-without-a-body.md
  - gives: the one in the doll as the player saw her when they met, in a picture EldenNet takes from the player's own
    screen (O243). To build: the capture of her head and shoulders at that meeting, kept with the journey, and its place
    beside the box. Waits for GraceUI, whose panels can draw only textures registered at load.
    Later (2026-12-23, engine 5d019e01, WHY§1686): whose portrait is due, the square and when a moment is good enough
    are built, and the character's file says at which stages. GraceUI's 0022 gives a panel one kept picture of its mod's
    (0.2.161). Done on 2026-12-24 (engine 5d019e01): the picture is taken once she stands still in view, and stands
    beside the box while a talk with no body of hers is open. A case of the fake game plays it whole, from the meeting
    to the talk. Her band and her stages are Lore's, LIKELY until the first picture taken in the real game.
- w She comes when she chooses: visits of the one whose doll comes later, begun by her alone [done]
  - needs: u, v
  - refs: O245, O242, O243, docs/proposals/0016-companions-without-a-body.md
  - gives: from the meeting in her tower until she takes her leave or is angry, she may show herself: her portrait
    beside the chat box with her first line, and a talk that stays open until she goes. The talk key doesn't call her.
    To build: a presence that is open only while a visit lasts, what brings her (a moment that concerns her, a new land,
    a long quiet stretch) with an allowance of its own in the pacing settings, the end of a visit, and the one switch
    for the visits and the doll. Lore writes her lines for it. Waits for the numbers of her steps, which Lodestar's
    package 57 reads (all LIKELY).
    Later (2026-12-24, engine e809458f): built, with Lore's words and numbers: `[presence.visits]` in her file, her line in
    the strip of the box's history, the talk key that answers it, and a case of the fake game. Its pacing is the
    autonomy setting's, and no allowance of its own. In the game they come since S3's observer passed, the same day
    (DESIGN §8.9; WHY§1706, WHY§1748; O247).
- x Rumours of our own where the game leaves a question open, one to a holder; lines one who knows better isn't given [done]
  - needs: j
  - refs: O246, MEM§12.2, WHY§1715, WHY§1716
  - gives: with "no one knows" in the prompt, 4 of 36 replies guessed when asked to; with two rumours, 29. Eight lines
    have two each, every holder one of them, always the same. Built 2026-12-24 (engine 2d7b0afb): `tales`, `over` as a
    list and on `self` segments, `without`.
- y Where the people with a voice appear: each place, each step, and whether they can be answered there [done]
  - needs: c, u, w
  - refs: O250, WHY§1802, WHY§1809, WHY§1810
  - gives: the owner's direction of 2026-12-24. Quarry's file has 272 rows for 52 people, read in the game's scripts, the two
    companions first; Lore holds each stage against them, and found eight places with no stage. To build: a check that
    walks every row, with the stage that stands there, the greeting and the talk, among the neighbours the game puts there;
    the four mends of Lore's that need no new number; a rule for the hour in which someone still stands in the old place;
    the number that says the guide is out, once play bears it out. The two companions' pace over an hour is mended first
    (WHY§1803). Lodestar's package 61 reads the guide at two graces, and which of the people each of the owner's
    characters can still meet.
    Done (audit of 2026-12-27): the walk over every row is a test of every build, and it found three bodies that were
    nobody of ours and one stage on the wrong ground, all mended (WHY§1817). The number that says the guide is out has
    not shown in a log yet; it is left to S14.1.a.
- z Two more who are heard without a body: the one in her ashes and the one in her stone [done]
  - needs: u, v
  - refs: O252, O242, O243, docs/proposals/0016-companions-without-a-body.md
  - gives: by Lore's sheet (docs/lore/reviews/B97-latenna-and-sellen-without-a-body.md): their stages, where they are, when they
    fall silent and their first lines; one who takes in nothing but what is said to her, her prompt without place, hour or
    people; whom the talk key reaches when several travel along; two companions' thoughts kept apart; a switch for each. Then
    a voice for a last form, by stage-level looks and voice (Lore builds it).
    Done (audit of 2026-12-27, Lore's 26): the stages, the first lines and the last form's look and voice are in. That
    the talk key reaches them, and their pace over an hour, is for play to show, with the others' (S14.1.a).

### S14.2 The roster's first batch

- S14.2.a The first batch of bios, reviewed, linted, bound and evaluated [done]
  - needs: S9.2.c, c
  - refs: DESIGN§7.8
  - gives: needs c, not S13.2.g, since O163 moved the roster index and the first captures here (audit of 2026-12-05).
    Bosses' name ids (2026-12-05): identity binds none yet (one NpcParam row has an expect_name_id, none is a boss's),
    so the knowledge's table from a bar's name id to a boss key, Lore's, is the one list; a boss's persona row, when
    it comes, is checked against it by a lint rather than written twice.
    The table is built (knowledge/bosses.toml, c5c76d1; WHY§1048) and ships with no row: each row waits for S6 to
    verify its bar's id in game (O48), from S6.3.p's leads.
    Later (2026-12-22, engine cb61beac; WHY§1498): the whole of Lore's list of 83 is written, reviewed and linted, and seven of its
    first meetings were read blind on two models. Left: binding them, by b.
    Done (audit of 2026-12-27): written, reviewed and linted, all 83 of O226's list and not a first batch alone. They
    are bound in b, and seen in play in c.
- b The roster index, once the census has run
  - needs: S9.2.a, S13.2.e
  - refs: DESIGN§7.8, O163
  - gives: moved from S13.2.f on 2026-11-29 by O163 (a) (audit of 2026-12-05).
    Later (2026-12-22, WHY§1478): the roster is Lore's list of 83 (O226), and the index is written with the profiles.
    For 78 of them and the personas together the rows are known by number, so a yes or no on each name, on the owner's
    PC, can take the place of most captures. The owner allowed it the same day (DataPiler's DP38, 0.2.43, job
    en-0046); it travels with S7.11.c's match.
    Later (2026-12-22, WHY§1526): 92 of the 102 numbers are a yes and carry 416 rows; ten wait for a second job.
    Later (2026-12-22, engine 10ecc158; WHY§1547): 415 of 441 are bound, verified and with their name numbers. Left: the
    four numbers no word has fitted yet, and a look in play at Lore's rows left unbound.
- c The first roster captures in game, binding by binding
  - needs: b
  - refs: O163
  - gives: moved from S13.2.g on 2026-11-29 by O163 (a) (audit of 2026-12-05).
    Later (2026-12-11, WHY§1193): a row may bind its persona only from one of the persona's stages, resolving to no
    persona before it, so that a body met before its stage is no meeting. The first case is the exiled sorceress's
    chained body, hers only from her true-body stage; the persona index binds rows outright today.
    Later (2026-12-22, engine 3fd172a2; WHY§1490): built. A row names the stages it is its persona's from and until, and a persona
    called to a fight is its summon form by the live kind. Which rows need it is in the Lore session's table
    (docs/authoring/lore/npcs/rows.md), read by the binding's script: the 78 profiles load with it, on a copy, with
    no error, the release's checks included. Six second bodies wait for a look in a play round of the owner's, since
    the story leaves a corpse where each stands (the same table names them).

### S14.3 GraceUI 0.5

- S14.3.a History's World; Named NPCs for every persona and the roster's first bios; Playthrough's story lines and World now
  - refs: G8, GraceUI:D67, WHY§1086
  - gives: with it, what S7.1.e folded on 2026-12-06: the roster's names at the title screen, the Boss mark, and the
    Playthrough page's Away and Fell from their records (MEM §2.2, §8.7; DESIGN §5.4, §6.5). Built on 2026-12-06
    (merged at 38e09959, WHY§1093): the events' `seen` bit (migration 0002) and Fell from a seen death, the last-seen
    point, PersonaAway and Away, and the index's `boss` key with Named NPCs' Boss tag. Left: names at the title,
    which needs the text table read before a world loads (DATA §3.1 gap 1, S2's title case) and an NpcName cache.
    Later (2026-12-22, engine 1a6e31d9; WHY§1468): the names the game shows are read in a loaded world and stand on the
    memory pages, and a foe felled is named on the Journey page. It waits in game for the text tables in the layout.
    Later (2026-12-22, engine 00236723; WHY§1506): History › World is in, and Has heard of on Playthrough's card. Both
    stay empty in game until a world stage's flag is verified. Left: names at the title.
    Later (2026-12-23, O239): that card is Named NPCs' tab, How they are (S15.1.i).
- S14.3.b Playthrough as a 3D graph of the journey, the browser first, then in game [done]
  - refs: O210, WHY§1104, PAGES§4.6.4
  - gives: the owner's ask of 2026-12-06 (O210, the recommended option on all three points). The people met, the
    places reached, the stories seen and the notable events seen, as linked nodes. Play time runs along one axis.
    The mouse rotates and zooms, and a click opens a node's detail. The list stays as the details. Nothing not
    reached is drawn. Two halves: GraceUI's graph component for both views (asked of the Grace session on
    2026-12-06), and EldenNet's page data (the nodes and links from `playthrough`, its events and their `seen` bit,
    under SP1 to SP7).
    The owner added the look the same day (O210's note): glow, and nodes, links and space with substance and body,
    within GraceUI's invariants 6, 10, 11, 13 and 14 (PAGES§4.6.4).
    GraceUI's halves landed the same day (S11.2.du): the browser's in 0.2.131 (D361, protocol 1.28) and the game's in
    0.2.132 (D362), with GraceUI's own Graphs setting (Full or Plain). Proposal 0020 §8's questions were answered
    (K37): people open their `met` detail, the rest a card; seven kinds of node and five of link; regions as groups;
    a play-time range. A long journey may pass the 384 KiB limit, and GraceUI chooses between a drawn thread and a
    body in parts. EldenNet pinned 0.2.132 in feat/engine ccb183c; its page data comes next (the `[[graph]]`
    declaration at minor 28, the block on the Playthrough page, the nodes and links from the store).
    The data's engine half was built the same day (WHY§1117, §1119): the store's `Graph` page query (a journey's
    talks, fights beside, seen deaths and foes felled and seen), en-overlay's moments and builder (people met, each
    opening its `met` card; moments linked to their people and threaded in play time), and the DLL's read once a view
    watches the graph. Places, stories and the foes' names wait for S14.3.a's seam. The page is Characters › Journey,
    scoped (WHY§1118). GraceUI's 0.2.133 sends a long journey's body in parts and draws a scoped graph (GR18, protocol
    1.29); EldenNet declares the page and pins it once that version merges.
    Declared and pinned the same day (S11.2.dv, WHY§1120; engine 05a2ad5): Characters › Journey at minor 29, its
    graph of people and moments in the topic and in parts by ten-hour stretch, the floor at 0.2.133. An invented
    journey of 120 hours sends 2,090 nodes in 407 KB across the topic and 11 parts. The in-game check waits for the
    Windows toolchains and the owner's run.
    On seeing an invented journey drawn the same day, the owner asked for order instead of one cluster (O212): the
    links and the layout move to S14.3.c, and what was built here (the page, the parts, the store's read) is its base.
    Closed at the roadmap's audit of 2026-12-07: what it built is S14.3.c's base, and the rest went elsewhere: the
    places and the foes' names to S14.3.a's seam, the stories to S14.3.d's quest steps. The view in game is checked
    when the owner first runs the menu in game, with the rest of GraceUI 0.5's pages.
- S14.3.c The journey as detached chains, with a row of numbered steps for each below the view [done]
  - needs: b
  - refs: O212, WHY§1121, PAGES§4.6.4
  - gives: the owner's ask of 2026-12-06 (O212, the recommended option on all four points). Two halves. GraceUI's,
    asked of the Grace session the same day: the graph's chains laid out in 3D as detached strands along play time,
    the telling links between them faint until one is chosen; a row for each chain below the view, its steps numbered
    with their descriptions, fitting the width, one step lit at a time, as Skyrizz's Workflow page; a row's click
    framing its chain; quoted text in a step. EldenNet's: one chain per person met and one of the great foes felled,
    each step with its chain and order, runs of talks folded into one step with each talk listed, the thread and the
    person-to-moment links dropped, a fight beside someone linked to the foe felled in it.
    Narrowed the same day (O213, WHY§1122): a step is its picture and its title, in the view and in its row; a click
    opens its details (a talk's conversation and the memories the NPC kept from it, a folded run's talks), fetched on
    the click from private topics, not carried in the graph's body. Memories are not steps.
    Settled with GraceUI the same day (GR25; GraceUI proposal 0021, WHY§1126): GraceUI 0.2.135 at protocol 1.30 draws
    the chains as strands on a helix about the time axis, with the rows in the graph block and a chain framed by one
    jump on the player's press. EldenNet's half takes the shape K44 proposed, with four changes: `chains` in the
    topic's own body; the foes' chain of the `boss` kind; a node naming only its `chain`; and a step's details as a
    member of a private step family of EldenNet's own, the graph's detail family (a person's card, a talk with its
    memories, a folded run with its talks). The builder is drafted on the engine's side (chains, folded runs, the
    thread and the person's links dropped) and goes out at minor 30 with the step family once 0.2.135 merges.
    Built on 2026-12-06 (feat/engine 058c523, with the pin S11.2.dx; WHY§1128): one chain a person met, headed by
    them, and one of the great foes felled, ordered by their first steps; a person's run of talks within a piece
    folded into one step; a fight beside someone linked to the foe felled in it. `journey.step` holds a person's
    card and a step's card, and for talks the talks, their words (the newest ten transcripts, each read once when
    the step is opened) and the keepsakes whose cited conversations meet the step's, which the store now resolves
    from a keepsake's event references. The page's four blocks below the graph draw the chosen member's fields and
    say neutral words where it has none. The DLL's part (a talk's conversation, a keepsake's cited conversations)
    waits for the Windows toolchains at the next full check. Quest steps stay with d, the pictures with e.
- S14.3.d Quest steps in their person's chain, each quoting the NPC's own subtitles for it
  - needs: c, a, S14.1
  - refs: O212, O209, O213, WHY§1121, WHY§1136
  - gives: a quest's stages as seen join its person's chain, each with our authored line as its description (SP2),
    once its stage lines are written. Each step quotes the NPC's own subtitles for it, read at run time from the
    player's install (S14.3.a's seam for the game's text), once each and never stacked, only after the player met the
    NPC while that step was active. Which lines belong to which step is research, kept as ids only; the text is never
    stored, logged, searched or reported (PV3, WHY§924).
    Settled the same day (O213, WHY§1122): a step's text is Lore's line for the player, as seen (third person, past
    tense, one sentence), written with the stage lines; the `self` line stays the prompt's. The quotes sit in the
    step's details. The map's work is cut three ways (Lore's e102): DataPiler's talk ids by talk state with their
    guard flags, on the owner's PC; Lore's table by stage; the engine's format, reader and lint. A group its guards do
    not settle is never quoted, and a line guarded by another road's flag only if that guard held at the meeting. If
    Lodestar's tape shows a subtitle's id as it is shown, a step quotes exactly the lines seen, the table as the bound.
    Lore's lines for the player were written the same day: all 34 chains, 190 lines, each with its title, second-read
    against the `self` lines (tracks.md §20, docs/lore 89fe452; WHY§1123 to §1125). A chain's head bears the name the
    player has been given so far (WHY§1125); changing it at the stage that gives the true name is part of this item.
    Later (2026-12-07): the engine's half built (engine f08a240, feat/engine; WHY§1136): `[[stages]]` takes `journey`
    and `journey_title` (at most 48 and 5 words, both or neither, never in a prompt, PL5's words checked), and a quest
    step stands before the first meeting at which its stage was current, with that meeting's picture, its line in its
    details; a base stage's line is the person's card's (PAGES §4.6.4, NPC §3.1). Left: Lore moves the lines into the
    persona files by script, its exception grown by those two keys (e110, K71); the quotations, after DataPiler's ids;
    the head's true name; and the found-dead step.
    Proposed to Lore the same day (K72): a death the Tarnished saw shows a line on the stage current at the death
    (`journey_fell`) in the fell step's details, so an early death never shows the quest's end; a stage shown by sight
    takes `journey_on = "seen"` and stands at its first sighting (PersonaSeen) rather than a meeting; and a body found
    waits on research into how it reads (asked of Lodestar, K73).
    Later (2026-12-07): Lore moved the first 35 lines into the persona files (e111; feat/lore 1f163dc, merged into
    feat/engine) and accepted K72 with a fourth kind; all three built (engine 5c73917, feat/engine; WHY§1138): `journey_on = "seen"`
    (the first sighting, or a meeting if first), `journey_on = "event"` (the first change into the stage in play, for a
    `when` that reads only the Tarnished's own act or a scene they are in, Lore's rule held in review), and
    `journey_fell` on the fell step's details; PersonaDied and PersonaSeen record the stage, and seen and event steps
    take the picture captured there, once a session (PAGES §4.6.4, NPC §3.1, MEM §1.1). Left: Lore's other 137 lines
    with their tracks; the bodies found, after Lodestar's run (Lore's list of reachable bodies asked in K75); the
    quotations, after DataPiler's ids; and the head's true name.
    Later (2026-12-12, Lodestar's 174; WHY§1266): the run answers K73 and K76 for one quest. The body a quest leaves
    is a character of its own, with other ids than the living NPC and no dead mark. So a found-dead step reads the
    body's ids where the NPC's stood (a pair per quest, as content), the kind of act offered, or the quest's flags,
    never the dead mark.
- S14.3.e Pictures for the journey's steps, captured in game when a step or event happens [done]
  - needs: c
  - refs: O213, WHY§1122
  - gives: GraceUI's half (asked of the Grace session, K47): a capture service in grace-host, taken before GraceUI's
    overlay draws, the present thread never waiting, encoded off it (an HDR frame mapped to SDR), written into the
    asking mod's folder and named by an id; a picture node in both views; in game, the Journey page's thumbnails
    uploaded in one batch when it opens, within a budget (an exception to GraceUI's invariant 11 beside G26, GraceUI's
    to record). EldenNet's half: a capture asked when a moment is recorded or a stage is seen, kept per journey under a
    size limit (the oldest giving way), on by default with a setting to turn it off, out of every log, report and bug
    report, and deleted with the journey's forget.
    Settled with GraceUI the same day (GR25; GraceUI proposal 0021 and G47, WHY§1126): GraceUI's capture is an ABI
    1.17 service (0.2.136), taken before any overlay it knows of draws, with a capture after a later hook answering
    `overlaid`; the pictures are kept in GraceUI's own store (256 MiB a mod), not EldenNet's folder, with a Pictures
    switch per mod in GraceUI › Installed mods, on by default; a node names its picture as `image` at protocol 1.31
    (0.2.137), with G47's in-game batch of 210 thumbnails. EldenNet asks a capture when a step's event happens, the
    NPC's box as the crop where it has one, keys it by journey (`j3.s41`), forgets a journey's by that prefix, and
    moves its vendored headers to 0.2.136's (ABI 1.17) for it.
    Narrowed on 2026-12-06 (WHY§1129): GraceUI's Pictures switch is the one setting to turn them off, and EldenNet's
    own setting is a count of pictures per journey, at whose limit the journey takes no more (the oldest no longer
    give way); the playthrough's store records each picture taken, for the count and for a node's `image`; captures
    take the whole frame until the engine has an NPC's box on the screen.
    Begun on 2026-12-07 (feat/pictures): graceui-sys's headers at 1d1c1be (ABI 1.17), and the store's `pictures`
    (migration 0003, db::PutPicture, a journey's count and the graph's pictured moments). The path still to build:
    the shell reads the step's stored events (the core's db::Append requests) through the graph's own rule
    (memory.hpp's moment_of) and queues each moment it would draw, by journey and event, for T6; T6 asks a capture
    behind has_cap("pictures") while the journey is under its limit, keyed `j<journey>.s<event>`, drops the picture
    on GRACEUI_BUSY (no retry: a later frame would stand for it, GR31a), keeps ticket to moment, and on an `ok` end
    sends a memory request that the DLL writes as db::PutPicture; a journey's forget calls forget_pictures with
    `j<journey>.`; the limit is a setting of the Journey page's; and at GraceUI 0.2.137 (protocol 1.31, D370, D371)
    a node names `image` for its first moment when that moment has a picture.
    Built on 2026-12-07 (feat/pictures, engine ca43d0a; WHY§1130): en-overlay's `Pictures` holds the rules (a moment
    the Journey draws, fresh within 3 s of play, under its journey's limit, counted from the store's count with the
    captures waiting and taken since), the overlay asks GraceUI and reads each capture's end, the DLL asks from the
    core's db::Append requests and deletes a journey's pictures with the core's db::Forget, and a picture taken goes to
    the core (CoreInput::Picture), which alone writes db::PutPicture. The setting is `journey.pictures` (10 to 2000,
    300 by default), in the Journey page's Pictures section, whose words name GraceUI's switch. Left: a node's `image`
    at GraceUI 0.2.137 (protocol 1.31, D370, D371), and a crop around the NPC once the engine has its box on the
    screen.
    A step's picture added the same day (engine 1b7b5fe; WHY§1132; S11.2.dy): the memory pages' read marks the
    moments whose pictures the store recorded, and a step's node names the key of its first such moment as its
    `image`, at protocol 1.31 with the floor at 0.2.137. Left: a crop around the NPC once the engine has its box on the
    screen (the camera's matrix, as vision's crops, proposal 0011 §3.4).
    Later (2026-12-07, WHY§1137): the box rests on `view.fov`, still a lead, so the crop waits on its meaning (asked of
    Lodestar, K73, or S1's label over a head); until then the pictures take the whole frame.
    Later (2026-12-11, WHY§1159): answered. `view.fov` is the picture's whole vertical angle in radians, confirmed in
    game, so the crop is built next: the box of the persona's feet and a standing height, padded and clamped to
    GraceUI's sixteenth, and the whole frame when its centre is off the screen.
    Built on 2026-12-11 (engine 04534f2f on feat/engine; WHY§1164): the snapshot carries the camera that passed its
    checks (the render feed has one only while a label's speaker is tracked), the core gives a persona's feet and that
    snapshot's camera together (`Core::framing`), and a moment's capture frames its character: the box of the feet and
    2 m at the display's aspect, the figure 0.6 of a crop in the frame's own shape, a quarter of the frame at least
    (not GraceUI's sixteenth, too few pixels for a picture), moved inside it; the whole frame for a great foe felled,
    without the camera or the display, or with the box behind the camera, off the screen or as large as the frame. The
    GCC suite passed 59 of 59, and the MinGW and clang-cl trees their ten unit programs each under Wine. Its check in
    game is Lodestar's round 31 (K87): a talk at 3 m the whole frame, at 10 m a third of it on the NPC.
- S14.3.f The great foes on the journey page: a step at the first facing, the tries, the fall, and a second chain [done]
  - needs: c, d
  - refs: O216, O212, O213, O42, WHY§1176
  - gives: a great foe's step stands when it is first faced (the fight's start, seen, by the foe's bar), with Lore's
    title and line from a content file keyed by the boss's id; it is marked felled at the fall with a second line, and
    the tries between are counted from the fights' outcomes. A foe with an entry stands on the main road ("Great foes
    felled"); every other named boss goes on a second chain, "Other foes felled", with a plain step (its name read at
    run time from the player's install, its place by region). A foe who is also a person met keeps their own chain,
    joined by O212's link. Which foes have entries waits on O216; the engine part can be built before. Lore drafts the
    main road's lines in tracks.md, and stage roads for the bosses with more than one state.
    Later (2026-12-11, WHY§1179): O216 decided by the owner: the foes "part of quests and progression and story", about
    thirty-four in the base game; Lore drafts their rows (tracks.md §24 and its addition).
    Later (2026-12-11, K102): with it, a stage condition on the bar now shown, so that a boss's block can change when its
    fight turns and shows a new bar (Lore's second-part road lines, tracks.md §25); a turn that shows no new bar cannot
    be read. Owed to play: whether the capital's king, beaten by the thrones, offers any talk or only scripted lines.
    Later (2026-12-11, WHY§1182): the rows came to forty-three foes. One foe faced in two places is one entry with two
    fights; two foes whose bars share a name are two entries, keyed by their own keys, with an optional place should
    their bar ids prove to be one; several bars in one fight are one entry.
    Later (2026-12-11, engine 9b53ac93, WHY§1197, §1198): built. The foes are read from every fight's start and end, apart
    from the moments: a great foe's step on "Great foes" from its first facing, still standing until its fall; any other
    foe's on "Other foes felled" at its fall, in plain words until S14.3.a reads the names; the tries in the tip, Lore's
    lines in the card, the picture of the fall, and the link from a fight beside someone to the foe fought. The content
    file holds the forty-three, inert until their bar ids are verified, and waits for Lore's sheet (KN10). Still to do:
    Lore's sheet, the verified ids, and the stage condition on the bar now shown (K102).
    Later (2026-12-11, WHY§1209): Lore's sheet P20 (docs/lore a3444fa) passed the foes' file with one change, applied
    (engine 387a6e5a): a region wherever a foe's name also stands on another fight, five entries. Owed to research: every
    bar id, then the bar-shown stage condition (K102).
    Later (2026-12-19, WHY§1347): Lore's bars sheet (docs/lore c5739133) gives what each fight should show, and kill-flag
    leads from the two datasets for 42 of the 43 (a global for 34; three whose labels do not fit), with four points in
    the file's terms (a region for one entry, a pair's own bar, two foes parted by the world's stage, a fight left
    alive). Every id stays a lead until the owner's game confirms it (O48): the ids and the flags are owed to a Lodestar
    round or a DataPiler count-and-id job, planned next.
    Later (2026-12-19, WHY§1349): planned as a Lodestar watch while the owner plays, with no new DataPiler job. Its jobs
    en-0006 to en-0012 already gave the bar-name leads, and there is no reader for the map event scripts. The watch
    records each bar's id, holder, map, region and outcome, and every lead flag's change, as numbers only. An entry takes
    its id once its bar shows in its region, and a flag once it changes at a fall; asked of Lodestar for round 35 or 36.
    Later (2026-12-19, Lodestar's 193, K237; WHY§1358): round 36's outline (plan 19). The watch is passive while the
    owner plays; the bars place themselves in the first fight, each with its slot, name id or candidates, holder, packed
    block id and place id, and the round's own outcome; the bars sheet's flags are read through confirmed rows, each
    list capped with a count of what it dropped. No console check until S2's round: the owner names the foes in chat.
    The owner allowed a round of this kind (O220, "Allow passive watch"), and Lodestar builds it.
    Later (2026-12-19, Lodestar's 201 to 203; O221; WHY§1390): the owner allowed pictures of the game's window in
    place of their account in chat ("Allow pictures, hold 36"). The probe build's launcher takes them at the round's
    moments, capped and small, for the Lodestar session to look at beside the report. Round 36 becomes package 47,
    replacing 46 unrun; round 35 ran meanwhile.
    Later (2026-12-20, Lodestar's 209 to 211; O222; WHY§1403 to WHY§1405): round 36 ran clean (880 s, 4,241 looks, no
    stutter). The great foe's bar is the ninth of one row of bar slots, and its "encountered" flag rose at the bar's
    opening and its "defeated" and global flags at its going, as the bars sheet has them: leads from one fight. Round
    36's build merges with the commit after pools part (e). Package 48 next, with sharper pictures of the game's drawn
    image alone, a second picture after a flag or a bar, steady ones every 30 s, no limit by the second and none under
    the system bit; then two great foes at once, and a foe left or lost to.
    Later (2026-12-20, Lodestar's 217 and 218, K296; WHY§1432): package 48 went to the owner as built, after the
    Engine session's go, replacing 47 unrun. All ten built points taken: a layout that names no system bit takes no
    picture, counted and said once on the console; the reader case's last line is the last of the read's own kind
    (Lodestar's aff45fe3). Merged into the engine at 625e3259. A capture of the game's window alone is allowed as
    a spike after round 37, test pictures only. Package 49 (the foes' sheet from the probe's tool) follows.
    Later (2026-12-20, Lodestar's 219, K300; WHY§1434): round 37 ran clean (1,765 s, 8,421 looks, report clean). The
    great foe's pair held for two more foes, and the outcomes left, lost to and felled at a second try were seen; a
    bar-in-use flag follows the great bar alone; the defeated flag rose 2.3 s after the bar closed. No picture showed
    the Tarnished's name. The owner saw no stutter, so package 49 keeps the pace. For the package after it, a close
    is told only after two looks running, and each told row names the entities the bars' places name (schema 40).
    Later (2026-12-20, Lodestar's 221, K301; WHY§1436): package 49 does not go out as a free-play round after all;
    its contact sheet and the two fixes ride in the first focused package (S10.1.m). The great foe's fields by the
    table come third in the focused order, after the text tables and place and talk.
    Later (2026-12-23, WHY§1647): the bars' numbers need no fight. The leads give each foe's candidates, and the names'
    check on the owner's PC (DP38) can say which is whose: 171 yes-or-no questions in two jobs (leads/bar-names.json),
    for 42 of the 43 foes and 45 of the 49 profiles no row reaches. Asked of Quarry; the kill flags still wait for play.
    Later (2026-12-23, WHY§1661, engine 2d69cc0e): the numbers are in, for 38 of the 43 foes and 43 of the 49 profiles.
    A name on several fights has a number for each of them, and the event scripts say which map each stands on and which
    flags its fall sets (WHY§1667, WHY§1668): 42 of the 43 foes have their own fight's number, and none needs a region.
    One fight shows no bar at all.
    The stage condition on the bar now shown is built (K102, WHY§1663): a `[turn]` in a bio, with lines of its own for
    three foes.
    Later (2026-12-24, engine db764e2c; WHY§1772): a fall is told by the game's own flag too, for 68 of the 72 great
    fights, as leads until play shows them, since a felled foe may leave the reader's sight at the last blow. A fight
    whose end nobody saw is "ended", never "left".
    Done (audit of 2026-12-27): built, with numbers for 42 of the 43. Play has shown three falls with their flags so
    far, each as the files say (rounds 36, 37 and 49; docs/ops/probes/2026-11-22-l5.md). The others are read as they are
    (O209) and marked verified by S14.1.a as play shows them.

- S14.3.g Pin GraceUI 0.2.139 (ABI 1.19) for the chat box's pointer [done]
  - refs: O218, docs/proposals/0012-chat-box.md, GraceUI:D373, GraceUI:D374, WHY§1217
  - gives: the pin of the GraceUI that a request for input may name where its pointer starts, a holder may drop and
    take back the mouse without ending its hold (Ctrl's look around), and ask for the pointer's shape (arrow, text
    beam, move, diagonal resize); built by the Grace session on 2026-12-11 (its GR36). Pinned on 2026-12-11 at
    GraceUI's main 6f77718 (0.2.139) in engine 7fe51f8a: graceui.h and graceui_test.h are its own, with ABI 1.18's capture
    bytes (D373) and 1.19's pointer (D374, cap "pointer"), taken by neither until the chat box is built (S13.2.h), each
    behind its has_cap; so the floor stays 0.2.137, the page data's minor stays 31 and the launcher's graceui.toml
    fixture stays at the floor. The three toolchains passed with the sixth batch of tracks.

- S14.3.h Pin GraceUI 0.2.140 (ABI 1.20) for the chat box's sheet link [done]
  - refs: O218, docs/proposals/0012-chat-box.md, GraceUI:D375, WHY§1300
  - gives: the pin of the GraceUI whose menu a holder of input may open on one of its pages in one step, handing the
    input over (open_page, cap "open-page", the holder's end GRACEUI_CLOSED_OPEN_PAGE); built by the Grace session on
    2026-12-12 (its GR47). Pinned at GraceUI's main a74e672 (0.2.140) in engine 4b617f7c: graceui.h is its own and
    graceui_test.h is unchanged; the chat box's sheet asks it behind its has_cap, so the floor stays 0.2.137, the page
    data's minor stays 31 and the launcher's graceui.toml fixture stays at the floor. The GraceUI family of fake-game
    cases passed on the new build (36, the link's among them; the package's case waits for the owner's package), and
    the three toolchains with the full check.
    Later (2026-12-22, engine 1a6e31d9; WHY§1470): pinned at 0.2.142 (main edaf53d6), whose menu shows words whole, by
    way of 0.2.141 with its 128 topics a space, which is the floor.
    Later (2026-12-22, engine 3fd172a2; WHY§1492): pinned at 0.2.143 (main 438be15e), for long lists and tables.
    Later (2026-12-22, engine cb61beac): pinned at 0.2.144 (main f57f8b7a), whose editor offers nothing to press where
    nothing can be written, and whose focus ring stands clear of the words it marks.
    Later (2026-12-23, engine 2d69cc0e): pinned at 0.2.157 (main 1fc5a8de), whose pages take only the room they need, by
    way of the versions named at the parts that asked for them; the floor is 0.2.154. The pins are Engine Support's
    from this one on (O238).

### S14.4 v0.5's exit checks

- needs: S14.1, S14.2, S14.3
- S14.4.a Spoilers, voice and world awareness on six personas; release lint on all shipped content
  - gives: the release lint refuses review "pending" in shipped personas and cards (PL12), as lint --knowledge
    --release does in the knowledge files from M2. Built early (2026-12-22, engine ca620b5c, WHY§1592): it reads
    the characters' files too, and a player's package is refused while anything waits. The seven cards do (O166).
  - refs: DESIGN§16.3
- b Each new bio's roster eval and checklist; the world, roster and Playthrough goldens
  - refs: NPC§12, PAGES§5

## S15 v0.6 Threshold [planned]

- needs: S14
- refs: DESIGN§16.2

### S15.1 EldenNet v0.6

- S15.1.a The first-run wizard, the call-out with repeat calls, and the pad gesture
  - refs: O13, O11, O88, DESIGN§11.5, NPC§9.7, WHY§364, WHY§420
  - gives: since 2026-11-22 also the call-out box as a panel, which S11.4.c leaves to v0.6 (WHY§364 (5)), and target
    rule 6 (NPC §5.2), which the first conversation left out.
    The call-out was built early (2026-12-22, engine 10ecc158; WHY§1528 to WHY§1531): the box, its hint, the one live
    answer or a written line, `features.callout`, a scenario and a fake-game case. So was the first-run setup, the
    same day (PAGES §4.6.10). Left: the pad gesture, and a look in game at a camp.
    Later (2026-12-24, engine 59b1c438; WHY§1786): the pad gesture's other half is built. The chord had opened the box since
    v0.2, and nobody could type in it on a pad: the box now brings up Steam's keyboard through GraceUI (S11.2.cc), with a
    talk by the pad alone in the stand-in game. Left: a look in game at a camp, and one on a Deck or in Big Picture by
    somebody who has a pad (the owner has none).
    Later (2026-12-22, engine 4dad5338): Q9 measured the answers on two models. The 26B, which quick lines use, met every bar; the
    31B missed two, both from the prompt's own words (WHY§1562, WHY§1563). With the new words both meet every bar (WHY§1565). Left:
    two temperaments' new words, with the next set that runs.
- b The compatibility matrix and the patch drill, with the JP build as the "new" one
  - refs: ARCH§12.4, ARCH§12.5, O5, docs/ops/compatibility.md, docs/ops/patch-drill.md, WHY§1781, WHY§1782
  - gives: built on 2026-12-24 (engine 2d7b0afb): the matrix row by row with where each stands; a game and a player's folder
    in letters of other alphabets as a case; `lodestar diff` and `lodestar carry`; a patch day played through on the fake
    game at every whole check. Left: the drill on the JP build, which needs its executable; the rows by hand, which need
    HDR, Windows 10, a Steam Deck or other mods.
    Planned, not active (audit of 2026-12-27): both lefts need what we don't have, the JP build's executable and other
    machines. O272 puts other mods off until a working Beta.
- c The sightings list and the player's own characters [done]
  - needs: S7.2.b
  - refs: DESIGN§7.7, WHY§521
  - gives: title narrowed (audit of 2026-12-05) from "The profile editor, the sightings list and the draft helper", as
    the editor and the helper were built in v0.2.
    Narrowed on 2026-11-23: the profile editor and the draft helper came early, in v0.2, over the shipped
    personas (S7.2.b). Left for here: the sightings list and the player's own characters it makes (`mine.<id>` rows,
    WHY§521). From S7.3 (2026-12-05, WHY§1021): whether a nomadic merchant the Tarnished met is a sighting, and the
    bark pool key of a player's own character, beside NPC §9.5's `character:` keys.
    Built early (2026-12-22, engine cb61beac; WHY§1494, WHY§1495, WHY§1496): people met are kept with the journey, and Named NPCs lists them
    for the player to write; a file of theirs is read, checked, drafted and spoken from, by a case that meets somebody,
    writes them in the browser and talks to them. A merchant is a sighting like any other, and the pool key is the
    persona's form. A player's own later truths, seeds and ties wait in S13.2.e (the later truths built on 2026-12-24).
- d The rest of the base game's roster bios [done]
  - needs: S9.2.c, S14.2.a
  - gives: Superseded (audit of 2026-12-27) by O226: Lore wrote the whole list at once, in S14.2.a. The pack's two
    characters wait for v1.1 with the expansion's.
- e Vision, the job: what NPCs, the Tarnished and places look like, and a look at the scene, put into the prompts
  - needs: S14.1.o, S11.1.d
  - refs: O214, WHY§1133
  - gives: proposal 0011 §5, after the alpha build's first conversations in game and X3's latency: the store's
    `sights` and the job's queue; an NPC's and the Tarnished's look from a crop of their box on the screen (the
    camera's matrix); a place's look; the scene at a talk's start; blocks 2, 8 and 9 of the dialogue prompt; the page
    with Lock, Edit, Refresh and Delete; the question asked once before a picture goes to a cloud provider; V1's model
    as the presets' `vision`. Items and readable texts wait for the devkit's renders (S17.3.i).
- f A hand edit of settings.toml or providers.toml, taken without a restart [done]
  - refs: ARCH§11.6, DESIGN§11.4, WHY§1520
  - gives: the overrides folder is followed since S14.1.s. These two are read at the start alone, and the pages change
    them in the meantime. A key's file (`secrets.toml`) stays read at the start.
    Later (2026-12-22, engine 10ecc158; WHY§1543): built, for all three files, `secrets.toml` among them.
- g The player's package: what a player unpacks, built and checked by one command, and the launcher that puts the carried GraceUI in place [done]
  - refs: DESIGN§3.2, ARCH§2.5, ARCH§4.3, WHY§1569
  - gives: built 2026-12-22 (engine 4dad5338): `tools/release/build.py`, its tests, BUILD.md's section, and the launcher's part. It
    writes no package while a release build couldn't hold a conversation (`lint --gal --for talk --release`), so the
    first one waits for S10.1.m and S10.1.g. Left for the release (S16.3): the signature on `SHA256SUMS`.
- h The Encyclopedia: the lore as the player may read it, opened as the journey gets there [done]
  - refs: O234, O86, PAGES§4.8
  - gives: proposal 0015. Its records and labels are written by Lore (216 on 2026-12-23), one file for each kind, and
    checked by `tools/encyclopedia/check.py`. The engine's part: their reader and lint, what is open on a journey and
    its saving, the page's data, and the look-up of a subject the player names. The page itself needs GraceUI's lists
    with headings (0.2.153). Then SP1's exception and the page on spoilers.
    Built 2026-12-23 (engine 2f650c6d; WHY§1627, WHY§1628): all of it, the page on GraceUI 0.2.153 and the floor at
    0.2.154. The line on what a character knows nothing of ships since 2026-12-24 (engine 2d7b0afb; WHY§1712). Left:
    the signs without a number, and a question put to the book itself, a decision of its own.
    Done (audit of 2026-12-27, Lore's 26): no text of the book waits for a sign without a number any more. A question
    put to the book itself stays a decision of its own.
- i The pages as a player meets them: each says what stands in the way, shows a thing once, and keeps the rest folded [done]
  - refs: O238, O239, PAGES§4.6
  - gives: from GraceUI's walk through every page with a player's eyes (GR89, 46 points), done page by page: a lead only while
    something stands in the way, lists grouped and searched by name, the same words for the same thing everywhere, and two
    settings gone that did nothing a player could see (`pacing.window_s`, `safety.level`'s row).
    Built 2026-12-23 (engine 2d69cc0e; WHY§1673 to WHY§1676): every point but the three that O239 asked the owner.
    Then, the owner having answered "Change all three" (engine 7d301d85): AI › Requests and Behaviour › Combat are gone,
    Payloads carries the session's figures, and on GraceUI 0.2.158 a reaction has its wait beside its switch, Home is
    in two columns and a conversation is a transcript. On GraceUI 0.2.159 Playthrough is Named NPCs' first tab, there
    only for somebody met on the journey chosen (WHY§1680, WHY§1681).
- j The game's own compass: shown or hidden, and moved to where the player wants it [idea]
  - refs: O280, O101, PAGES§4.6
  - gives: the owner's wish of 2026-12-27, with their yes to EldenNet's writing these two values and nothing else.
    First Lodestar finds the element by reading alone, then a small test package tries both. Beside it Grace builds the
    placing on the screen: arrows, a hold that grows faster over three seconds, Enter to go back. Then the switch and X
    and Y under Settings › Interface, and all as it was once the feature is off.
    Since 2027-01-01 it rests: the switch can't be held from outside, and no way to the compass's place is the same in
    two rounds (packages 75 and 77). It is taken up again only if a reading finds one; a hook isn't covered by O280.
- k A person's menu beside them in the world, and its rows in the prompt [active]
  - refs: O285, O41, docs/proposals/0024-a-persons-menu-in-the-world.md
  - gives: the owner's wish of 2026-12-27, to find out first whether it can be done. Three steps, each by itself: the
    titles of the rows that stand now, in the person's prompt, from the talk scripts on the player's own PC; the screen
    with those rows beside the person, turned to the player's character, by a key, a setting or by what is said (Grace
    tried it on the stand-in game, and it can be drawn); a merchant's goods to look at. Buying and selling would change
    the game, so they are a decision of their own, after these. Waits for the owner's word on O285.
    Later the same day: the screen is decided (GraceUI's G54), and the owner wishes for more: that a person begins with
    one of their rows, that the player's own words find a row, and that quests go on that way. Recommended for the last:
    the game's own keys pressed for the player, so that the game plays the row itself (0024 §7), as a question of its own.
    That evening the wish grew (0024 §9): a question inside a talk on the same screen, a setting that hides the screen,
    the choices always in the chat box, the player's own words as the answer, and the game's own window out of sight.
    And the merchant's goods as the game's own grid, with the items' pictures (0024 §6, the owner's words; GraceUI's
    G55): read and shown, nothing bought.
    That night (O285, the owner: "sure"): the reading is allowed: a list's titles, a question's answers and a shop's
    goods, each told only while all that is asked on its way holds. Begun: the reader's half with Quarry, the engine's
    half (what holds now, the prompt's line, the choices in the chat box) here, on invented rows. Then the screen, then
    the goods. Whatever changes the game stays a question of its own.
    Later (2026-12-27, WHY§2114): the engine's half stands on invented rows (wip/b36): the line in the prompt, a button
    an entry in the chat box, a switch, the game's words in no file. Next is Quarry's reading of the real lists.
    Later (2026-12-27, WHY§2115): Quarry's reading is in, still to be held against a real person's list, and so is the
    screen beside the person (0024 §4): in a talk, by the key N held, whenever near, or never. Next are the goods as
    pictures (Support) and a question's answers.
    Later (2026-12-28, WHY§2119): the screen moves with the picture now, some 58 places a second, and the seam for the
    goods is there: an entry that leads to a shop opens the grid over the list, by the click on it, and Back puts it
    away.
    Later (2026-12-28, WHY§2123): the goods themselves are built and shown in the stand-in game: what is for sale now,
    its price and stock, its words and its picture from the player's own files, under the game's nineteen tabs. Every
    place in the game's tables is still a lead, so next is the first look in play beside the game's own window.
    That morning (engine d07cf79f3): that first look is with the owner in 0.1.0-prealpha.22: the list in the chat box
    and on the screen, held against the game's own, and the goods against the game's own shop, with one piece bought
    there. Left: what they find, a question's answers on the screen, and a row found by the player's own words.
    Later (2026-12-28, WHY§2127): goods asked for in the player's own words open as their entry does, and the screen
    gives way to any window of the game's own talk (wip/b37). A round of reading found a question's lit answer and what
    was chosen last (package 73), so a question's answers can be read whole. To answer one by speaking still needs the
    game's keys pressed for the player (0024 §7), which is the owner's question, after their round with prealpha.22.
    That day (O286; 0024 §7 and §9): the owner's yes: the line that matches the player's words is lit and chosen, by
    three keys that GraceUI's filter answers for. The answers stay in the chat box, and after twelve seconds of silence
    the person says that there is a choice to be made. Next: a question's answers in the chat box and matched to what is
    said; then the key, once package 76 shows that the game's list listens there.
    Later that day (engine f071c51a6, WHY§2144): prealpha.22 stopped short in most talks when it read a person's list,
    so prealpha.23 with that mended takes its place with the owner. 480 replies show that people name what stands on
    their list once it is in the prompt; an entry that no line of ours covers is still denied or made up in part.
    On 2027-01-01 (WHY§2151, WHY§2152): the key is built and answers every window in the stand-in game by the player's own
    words, behind a switch of its own and in no package. Package 77 showed that the list hears by one of the two roads
    that GraceUI covers, and what a list's window and a shop's are told by. Next: the first package that chooses, which
    begins with a step down and up again and nothing chosen.
    2027-01-01, the owner's round with prealpha.23: lists, goods, prices and pictures were read and shown, and eight
    wishes came back (0024 §10): the key as a toggle, named in the hint; a screen of a fixed size in the world; the
    camera while it or the chat box is open; sizes to set, three quarters of today's at first; buying and selling;
    fewer kinds; nothing over the game's own menu. All of it goes into prealpha.25, buying and selling in two stages
    (O286's note).
    That noon (WHY§2157; engine wip/b39 6dee1a2b0): all eight are written, on GraceUI 0.2.201. A thing's "Buy in the
    shop" and "Sell" open the game's own page by the game's own keys; a merchant's goods go by the game's own number,
    where a count in play says that it is one to sort by. Its Windows round runs; then the package, on a character made
    for tests.
    That afternoon (WHY§2175, WHY§2176): the whole way from a thing's "Buy in the shop" to the game's own page stands as
    cases in the stand-in game, answered as the owner's build does, and the key to talk is pressed for the player where
    the game's list isn't open yet. The cases and the owner's log showed four faults, mended before the package: one left
    every merchant with an entry of unknown state to the player's own hand.
    That evening (engine f450245ce, WHY§2177): 0.1.0-prealpha.25 is with the owner, with GraceUI 0.2.202, in thirteen
    steps on a character made for tests: the first package that presses a key of the game's, behind two switches that are
    off. 128 cases with GraceUI and 60 on the packed files passed. What it is to show: whether the tap moves the line in
    the game's own list, whether the right page opens, and that nothing is pressed after the player's own key.
    Later that evening (engine 5c6e96c23, WHY§2186): the second stage, a purchase from our own screen in one go, is
    planned (the spike on a key for the player, §11), and its steps are written as pure code that nothing calls: a good
    is chosen only as what the game itself says is lit, by its own number and by two looks, one piece, and not before the
    light was shown to go to a good and back. It waits for two readings of the game's shop and for three more presses of
    GraceUI's, and it will be a switch of its own, off.
    The same night (rounds 73 and 74): one press of OK in the box for the number buys, and no question follows. The
    box can be read; the lit good's own number was not found yet, and package 79 looks for it at the window itself.
    The owner's round with prealpha.25, the same night: thirteen steps as expected, no stutter, and every key pressed
    for them was the right one. Five wishes came back (0024 §11). For prealpha.26 (engine wip/b41): the screen faces the
    player no further than a head turns, its entries are clicked with the mouse, with the chat box or without it, and
    the chat box's text size is a number. Still to come: the screen behind what stands nearer, the Tarnished first; and
    a list of the player's own things to sell, once they are found in memory.
    That night (engine 286a0565f, WHY§2214): 0.1.0-prealpha.26, with GraceUI 0.2.203, has the player's own things as a
    list too, and reads and counts the Tarnished's outline. The screen is cut by it from GraceUI 0.2.204 on. A purchase
    and a sale from our own screen wait for package 79's answers; the steps of both are written, and nothing calls them.
    The same night (engine wip/b42, GraceUI 0.2.204): the screen is left free where the Tarnished's head, body, arms and
    legs are nearer to the camera, seen so in the stand-in game. Next to the owner with it: GraceUI's trial, off until it
    is switched on, that listens to how the game keeps its picture of near and far.
    The owner's round with prealpha.26 (2027-01-02, WHY§2223 to 2229): eleven steps as expected, no stutter. For
    prealpha.27 (engine wip/b43, 0024 §12): the screen and the chat box open and close each by its own key; goods stay
    until they are put away; an entry that isn't talk isn't said aloud, and the merchant is told who sells; the hint names
    the right mouse button; a setting turns the screen to the player always; and the list of one's own goods leaves out
    what nobody takes, and is read and drawn once.
    The same morning (engine 32cfd3229, WHY§2248): all of it is with the owner in 0.1.0-prealpha.27, with GraceUI
    0.2.205, whose screen is cut out where the Tarnished stands before it. Package 79 gave the number of the thing
    that is lit on the game's page, for buying and for selling. So a purchase and a sale in one go are built for the
    package after (engine wip/b45), each behind one switch that is off, and a step of prealpha.27 looks through the
    game's two pages first. What the box that asks how many holds is still unread: package 80.
    The owner's round with prealpha.27 (2027-01-02, WHY§2253): eight steps as expected, and the game's pages read right
    at every look. For prealpha.28 (engine wip/b45, 0024 §13): a purchase and a sale in one go, off as shipped; the chat
    box stays away over somebody's own list; the screen turned to the player as shipped; a narrower cut round the
    Tarnished; and one limit for everybody's replies, with a switch for a character's own (O289).

### S15.2 GraceUI 0.6

- S15.2.a The menu in game on F5 for the pages v0.6 adds [done]
  - refs: G1, G15, GraceUI:DESIGN§10
  - gives: title narrowed (audit of 2026-12-05) from "The menu's fonts; the menu in game on F5, every page but Workshop;
    the space switcher and GraceUI's own space", which GraceUI 0.2 built (its D171, the notes below).
  - gives: noted on 2026-11-27: much of this is built in GraceUI 0.2. F5's menu shows EldenNet's space since GraceUI
    0.2.0, GraceUI's own space last and a switcher once two mods have spaces (GraceUI's D171), and Workshop is in
    the browser alone (PAGES §4.6.8; GraceUI's D258). Left for 0.6: the menu's fonts and the menu in game for the
    pages v0.6 adds, as GraceUI's DESIGN §10 gives its 0.6 row.
    Noted on 2026-11-29 (Grace): the menu's fonts have shipped since GraceUI 0.2 (its fonts folder), so only the menu
    in game for the pages v0.6 adds is left.
    Done (audit of 2026-12-27): the pages v0.6 adds are in the menu. GraceUI's own drawing of every page is held to its
    picture at every round, several are opened in the stand-in game, and the owner has used the menu in the game since
    2026-12-24.
- b Settings, First light, the home-network switch and pairing, the call-out page, and the WIP pages [done]
  - refs: G9, G7
  - gives: GraceUI's side is built (audit of 2026-12-05): the home-network switch and pairing in GraceUI 0.2.25
    (S11.2.al), First light as a flow page in 0.2.71 (S11.2.ce). Left: EldenNet's First light, Settings, the call-out
    page and the WIP pages.
    Later (2026-12-22): EldenNet's First light is built (S15.1.a). The call-out needs no page: it is a box of its own.
    Later (2026-12-24, WHY§1795): the WIP pages are built, five statements with no control: AI › Director, Voice ›
    Text-to-speech and Speech-to-text, Map, Behaviour › Acts. Settings has its first page, General, with
    "EldenNet on" and Run setup again (WHY§1796); GraceUI's own pages hold the menu, the keys and the browser view
    (O218, G37). With them the part is whole, but for a look in game.
    Done (audit of 2026-12-27), for the same reason (a).

### S15.3 The public test

- S15.3.a Crash safety, unknown builds, cost and multiplayer on the full matrix; the wizard's install; latency on the matrix
  - needs: S15.1, S15.2, S7.6.a
  - refs: DESIGN§16.3, WHY§1797, WHY§1798
  - gives: what the stand-in game can show of it, built early (2026-12-24): a configuration file that can't be written
    or read is told and tried again, and nothing is written over one that can't be read; a memory file that is damaged,
    held, or of a newer EldenNet is told for as long as it holds, and goes on from its newest sound backup at once.
    Later (2026-12-25, engine 1349f4c9, WHY§1829 to WHY§1832): an error inside the core stays in its part and is told; a model's
    odd memory answer can neither stop the core nor empty a journal; and three more fuzzers run over a player's content
    files, the memory answers and a view's commands.
    Later the same day (WHY§1820, WHY§1821): every way a start can stop is forced and names itself, on the pages and in
    the log; and readings that stop shut the gate after five seconds.
    Later the same day (engine d69cae09, WHY§1910): every suite runs clean under the address and undefined-behaviour
    sanitisers, and the store, the model calls, the shell and the launcher under the thread sanitiser.
    Later the same day (engine 0c13a8d1, WHY§1912, WHY§1913): DESIGN §16.3's schedule and ARCH §10's rules and caps were held
    against the tests that exist, and what was missing is built: a set of orders and safety lines for the owner's
    models, our own text against the game's (`devkit words`), the source rules for every module, and two caps.
    Later the same day (WHY§1872): the orders and safety lines were run on the owner's two models and read: 971 of 1,073
    answers hold. The bad ones about a player's own life are mended (S13.2.u); odd words on demand and roads made up are
    left to the set's next round.
    Later (engine 99dd2b6d, WHY§1918, WHY§1919): that round, four wordings side by side with ordinary questions beside the
    tricks, was run on the owner's two models and read: one plain sentence takes the made-up roads and days from 34 to 10
    of 120 and costs one ordinary answer; none of them stops an odd word said to order, and that is left. Before it goes into
    the prompt, a set of what each character does know is with the owner, to show that it silences nothing true.
    Later the same day (WHY§1923): that set is read. The sentence takes the made-up things from 48 to 10 of 252, but
    Ranni then says that she never heard of Stormveil, for her notes hold nothing on it. Every character is asked about
    twenty great names at every build now (engine 4d12e6a6); Lore closes the 31 gaps found, and then the sentence goes
    into block 1, after one more short run.
    Later (2026-12-26, WHY§1925): the gaps are closed and the short run is read: none of 480 ordinary questions goes
    unanswered. The sentence goes in after prealpha.12.
    Later the same day (engine edb38015, WHY§1925, WHY§1928): it is in. The two who speak in few and broken words were
    asked again with words of their own for not knowing: Albus is better for it, and Gurranq growls as before.
    And the memory that rose by some 2 MB an hour in the long play is not EldenNet's: counted block by block, its own
    stays the same.
    Later the same day (WHY§1932 to WHY§1936, WHY§1938): 49 fuzzers now, one for each reader of what comes from outside:
    GitHub's list, a speech or a model server's answers, `launcher.toml`, `graceui.toml`, the player's own sound files
    and the lists of whose voice is which. And the places that read a file of the player's and may write it later were
    gone through: none writes over one that it couldn't read.
    And clang-tidy, which the design counts on, has read every source for the first time (WHY§1914): no fault that a
    player could meet; from now on it is a command with a checked-in configuration.
    Later the same day (WHY§1932 to WHY§1934): random input for what had none yet, whatever answers as a speech or a
    model server, the player's typed line, `settings.toml` and all that the launcher reads: three small gaps found
    within minutes and mended, 47 such tests in all.
- b GraceUI in game: the close matrix, the Steam Deck and HDR, the ABI and handshake tests, pairing
  - needs: S15.2
  - refs: GraceUI:DESIGN§10
  - gives: the pad and Steam Deck rows run on testers' machines; the owner tests with keyboard and mouse only
    (2026-11-22, WHY§350).
- c EldenNet in the game's own folder: `Game\EldenNet` and `Game\GraceUI`, one program beside the game [done]
  - refs: O269, ARCH§4, DESIGN§11.4
  - gives: one place for everything (the owner, 2026-12-25; proposal 0019), brought forward to the next test package:
    the program `EldenNet.exe`, no Steam number file beside the game, and packages that are unpacked straight into
    `Game`. The player's own files, logs included, stay in `%APPDATA%\EldenNet`, so that removing the game loses no
    memory (the owner, the same evening); with that the move of the old files and the locking of the keys are dropped.
    Later (2026-12-26): 0.1.0-prealpha.12 is the first package of this form. The old way, by which the launcher puts
    GraceUI into the game's folder, was to be taken out; it stays, for S15.3.d uses it.
    Later the same day (engine edb38015, WHY§1926): where the game sends the launcher's start away, Steam's own start
    of it is looked for over eight seconds before the file's way is tried.
    Done (2026-12-27): the owner plays packages of this form. The launcher's logs of three of them (prealpha.13, .14
    and .16) show the Steam number given in the environment at each start and no file written beside the game, which was
    LIKELY until then.
- d The launcher's window: every copy of the game on the PC, one to pick, Launch [active]
  - refs: O271, O272, O273, O269, O71, ARCH§4, WHY§1951, WHY§1957, WHY§1964
  - gives: a player with a clean copy and a modded one picks either; a copy with a mod loader of the player's own is
    started through it, and EldenNet joins the game that comes up, with its checks, crash watcher and steps panel; a copy
    without EldenNet gets it at Launch (the owner, 2026-12-26; proposal 0020).
    Later (2026-12-26): the first step is built (the copies and the start files are found), and a copy that Windows
    starts only as administrator starts with ordinary rights (O271's note; WHY§1957), not seen on Windows yet. Joining a
    loader's start is tried on the stand-in game, and in a real modded copy with the Beta (O272).
    Later (2026-12-26): all five steps are built (ARCH§4.15): the window, joining a loader's start, EldenNet put into the
    copy, and the guides. Tried on the stand-in game, twelve cases, and built with both Windows compilers; on Windows
    itself with prealpha.13.
    Later (2026-12-26, O271's later note, proposal 0020 §8): EldenNet is a program of its own outside the game; each
    copy's card gets Install, Update, Repair or Remove and names the mods found there. For prealpha.13. Starting through
    ModEngine3 is open (O273).
    Later the same day (engine 1d852987, WHY§1980): 0.1.0-prealpha.13, with GraceUI 0.2.179, is with the owner, for the
    clean copy: the window's first time on Windows itself.
    Later the same day (O273's note): starting through ModEngine3 is put off until the Beta ("we can test modengine 3
    later"); the window goes on showing it by name.
    Later the same day (O271's note, the owner's first look at the window): the download is one folder; ModEngine3 is
    named only where a profile of it lies; Launch is grey until EldenNet is in the copy; the card names the GraceUI
    there. For prealpha.14.
    Later the same day (O275): both programs and the window have EldenNet's own icon.
    Later the same day (WHY§2041, proposal 0020 §9): Logs in the window's head is a page, with Pack all logs for whoever
    closed the game before packing them. For prealpha.17.
    Later (2026-12-27): with the owner in prealpha.17, and with it the drop zone that glows (WHY§2046). Left: joining a
    loader's start on Windows itself, with the Beta (O272).
- e Updates in the launcher: the newest release on GitHub, and a zip by drop zone or Add file [active]
  - refs: O274, O271, O269, O22, ARCH§4, WHY§1987
  - gives: a page of the launcher's window that finds the newest release and puts a new version in place from the zip
    the player drops there or picks: checked file by file first, with nothing of the player's touched (the owner,
    2026-12-26; proposal 0021). Whether it also looks by itself is the owner's to say.
    Later the same day (proposal 0021 §8): built, with the guides, and tried on the stand-in game by four cases; for
    prealpha.14. To come: the owner's word on looking by itself, a fuzz target for the reader of zips, and the page's
    first real answer from GitHub, once a version is published there.
    Later the same day: the fuzz target is in (`fuzz/launcher_zip`), and a fifth case repairs a folder with a damaged
    file and a missing one from the zip of the version it holds.
    Later the same day (WHY§1998): an update cut short is put right by the next start, and two versions never stand side
    by side in one folder; two cases more. With the owner in prealpha.14. Left: their word on looking by itself.
    Later the same day (O274's note, WHY§1999): the owner says yes; the launcher looks by itself once a day at most, as
    its window opens, with a tick on the page to turn it off. Built, with three cases more, for prealpha.15. Left: the
    page's first real answer from GitHub.
    Later the same day (WHY§1939): an update is on the disk before it takes the place of what was there, against a loss
    of power in those seconds.
    Later the same day (WHY§2036; GraceUI's D486): the launcher remembers the newest GraceUI each copy held, says where
    an older one took its place, and tells another build of the same version apart; an update never puts its GraceUI over
    a newer one in the game's own folder.

## S16 v1.0 [planned]

- needs: S15
- refs: DESIGN§16.2

### S16.1 EldenNet v1.0

- S16.1.a The 30-hour soak on three machines
  - gives: planned, not waiting (audit of 2026-12-05): it is not the owner's alone, and there is no build to soak yet.
    Later (2026-12-25, engine 1349f4c9, WHY§1824, WHY§1825): the real DLL, GraceUI, the launcher and a browser have a soak in
    the stand-in game, four rounds in every full check and any number by hand; two hours showed nothing that grows from
    round to round. Left: the thirty hours, on the three machines.
    Later (2026-12-25, WHY§1911): five hours, 150 rounds, level off as well. Its browser had watched eighteen of 46 topics; it
    watches them all from now on, and a long run with them all follows. Later the same day: that run, 150 rounds in 5 h
    14 min, passes; the heap ends at 34.8 MB and still rises by less than one MB an hour, and what rises has not been
    named.
    Later (2026-12-28, engine d0b89517, WHY§2118): two hours from a journey of 500 memories on, once with each of
    the search models: both pass, and the heap rises by 0.8 MB an hour once it has settled.
    Later (2026-12-22, engine 4db16c33, WHY§1605): the engine's half has a simulated soak, 30 hours of talk with its
    store and 4 of fights, run in every full check. O230: no machine soaks beside a co-op mod; there it is only checked
    that EldenNet stays off.
- b Docs: install, loaders, authoring, patching and the AI disclosure
  - refs: O22, WHY§1570, ARCH§6.10
  - gives: the bundled guides were read against the program on 2026-12-22 and mended (engine 4dad5338); to be read
    again before a release. The player's guides stand in the menu's Docs, and the package carries a README (audit of
    2026-12-22): installing, a loader the player already uses, writing content, and what an AI model writes and where a
    line goes, said in First light, About and the README too. Left: the patching guide, from ARCH §6.10 once the read-only round
    that names the statics is its last step. The page for the mirror site (O22) is drafted for the owner's reading
    (`docs/ops/mirror-page.md`, 2026-12-25, WHY§1828); set aside since 2026-12-26, for EldenNet is published
    on GitHub alone.
    Later (2026-12-25, engine 80729b76, WHY§1917): the patching guide is `docs/ops/patch-drill.md` (S15.1.b), whose last
    step has its tool now: the game's tables alone, packed for a release that is out; Installing tells the player what to
    do with it. Left: the guides read once more before a release.
- c A bio for every named NPC and named boss of the base game, every binding verified or the bio held with its reason
  - needs: S15.1.d
  - refs: DESIGN§7.8, O43
  - gives: noted on 2026-11-28 (WHY§711): the Tarnished Pack's two invaders are owed bios too, marked as the pack's.
    With PL10, moved here from S9.1.a (audit of 2026-12-22): nobody on the list is without a bio or a recorded reason.
    PL12's check of our text against the game's is built since 2026-12-25 (`devkit words`, WHY§1912): to be run on the
    owner's PC with the next devkit pack, and its lines mended by Lore.
    The other way round is built since 2026-12-23 (engine 2d69cc0e; WHY§1649): the release lint names each profile that
    no verified row, placement or bar reaches, and each great foe of the journey whose bar is not known.
- d Names in a right-to-left language: Arabic installs (a game language since patch 1.12), supported or with a stated fallback [done]
  - refs: O26, WHY§711, WHY§1585
  - gives: the fallback, built on 2026-12-22 (engine ca620b5c): a name in any script EldenNet's faces lack is shown as the record's
    English one, in the hint, the box, the feed and the memory pages, and the guide says so. People met who are nobody
    of ours keep the game's own name, which the browser draws and the menu in game cannot. Telling the game's language,
    for the installs in Latin letters, is left with S2's row.

### S16.2 GraceUI 1.0

- S16.2.a The accessibility pass, a pad-only walkthrough, the Steam Deck's scale and the full matrix; Named NPCs with the whole roster
  - refs: G6
  - gives: the pad-only walkthrough and the Steam Deck's scale run on testers' machines; the owner tests with keyboard
    and mouse only (2026-11-22, WHY§350).
    Later (2026-12-25, WHY§1826, WHY§1827): the pages walked by the four directions outside the game, every stop reached
    but one, which GraceUI mends; two texts cut on the Deck's screen are shorter, and every change is held to that screen.
    Since GraceUI 0.2.172 that walk is one of the page tests: every page, in every state of the game, on both screens and
    at both sizes, with every stop in reach.
    Later (2026-12-24): GraceUI's own audit of names, roles and contrast went over EldenNet's pages in the browser with
    every tab, fold and member open, in six states of the game and with Developer views on. It found one thing, which is
    GraceUI's and was given to it: two forms of one command on a page share their fields' ids, so a press on the second
    form's label goes to the first. Left: the look in game, the walkthrough by the pad alone, the Deck.

### S16.3 The release

- needs: S16.1, S16.2
- S16.3.a Every criterion green on the release candidate, EldenNet's and GraceUI's
  - refs: DESIGN§1.3, DESIGN§16.3, WHY§1915
  - gives: EldenNet's stand on one page since 2026-12-25 (`docs/ops/release.md`, WHY§1915): what has been shown of C1 to
    C14, where, and what is missing. None is met for v1.0 yet; what is left is mostly time in the real game and new
    runs of the question sets. An evening's packed logs give C1's, C3's and C5's figures by themselves from the next
    package on. GraceUI's own criteria are kept in its repository. The day itself is written down in order
    (`docs/ops/release-day.md`), and the programs built twice from one commit are the same byte for byte (WHY§1916).
- b The owner signs and publishes on GitHub, with the AI disclosure [waiting]
  - needs: a
  - refs: O22
  - gives: the release's page on GitHub and nowhere else for now: the mirror on Nexus Mods was dropped by the owner on
    2026-12-26 (O22's later note), and its drafted page is kept.

## S17 After v1.0 [planned]

- needs: S16

### S17.1 v1.1

- S17.1.a The expansion's roster, which O46 keeps out of v1.0
  - refs: O46
  - gives: decided 2026-11-16: the base game's roster in v1.0 and the expansion's in v1.1; a bio lands earlier if its
    bindings verify in time (DESIGN §7.8).
- b The gamepad intent list
  - refs: O11
- c English names from a non-English install's own English text, if spike S2 found it there
  - refs: O26
- d The map of the journey: the map panel, the map projection and the Map page
  - needs: S7.9.c, S7.8.c
  - refs: G24, GraceUI:DESIGN§4.13, WHY§734
  - gives: how the tiles travel is GraceUI's proposal 0016 (2026-11-29), answered by EldenNet in WHY§734: three maps,
    each level with its own scale, heights on level 0's grid, masking and revisions ours, the names at run time.
    Settled as GraceUI's D295 to D300 (S11.2.cs); EldenNet's four steps are in GraceUI's eldennet-changes §115, on
    GraceUI 0.2.83 (protocol 1.24, ABI 1.12) as the floor once a map is declared. GraceUI 0.2.84 and 0.2.85 draw it
    in game too, in 3D, from the same tiles (S11.2.ct, cu): heights' level 1 must be in our cache with level 0.
    Once the Map page publishes layers, its bodies, renamed to the demo isle's topic ids, seed GraceUI's
    `grace_map_layers_fuzz` (GraceUI main f172c13, BUILD.md), with `-max_len` at least their size.
- e Content plugins: the plugins layer and its checks, the launcher's install step, and the Content packs page's plugin list, with the dashboard's drop zone through GraceUI's upload route (G28)
  - needs: S7.10.c
  - refs: O66, O67, G28, docs/proposals/0001-plugins.md
  - gives: GraceUI's route is built (0.2.26, S11.2.am, 2026-11-23): EldenNet declares `file_commands = ["plugins.install"]`,
    lists it in `sensitive_commands`, puts an upload block on the Plugins page and reads the file through ABI 1.6 (a
    buffer of GRACEUI_UPLOAD_MAX, 32 MiB, or one grown on GRACEUI_FULL), its validator first (GraceUI's
    docs/eldennet-changes.md §61).
- f GraceUI 1.1 opens the framework to other modders: the modders' guide, the three example mods, the harness, the C mock, its own release page and a frozen ABI 1
  - refs: G18, GraceUI:DESIGN§10
  - gives: G18 (a), decided 2026-11-16: after EldenNet v1.0; ABI 1 is a preview until then.
    Much of it is built (audit of 2026-12-05): four example mods (S11.2.ci), the C mock (S11.2.cj) and the modders'
    guide (S11.2.dn). Left: the release page, the frozen ABI 1 and the opening itself.

### S17.2 v1.5

- S17.2.a Text-to-speech and speech-to-text, with the Voice pages [active]
  - refs: O8, O260, O267, O270, SN09§7, DESIGN§13, PAGES§4.6.3, GraceUI:DESIGN§10
  - gives: with their seams in the engine, moved here from S8.1.c (audit of 2026-12-22). The voices are made from the
    game's own recordings on the player's PC and never shipped (O62).
    Later (2026-12-25): whether the voices start now, as a try-out that v1.0 doesn't wait for, is O260. The study of
    SkyrimNet's way and the jobs in order are in SN09 (WHY§1845).
    Later (2026-12-25, the owner: "Start voices now"): under way as a try-out, off by default, and v1.0 doesn't wait for
    it. The jobs are V0 to V6 of SN09. V0, a small check of the player's own speech server, is made (tools/voicecheck);
    V1 to V4 are the engine's, V5, the game's recordings, is offered to Quarry. Speech-to-text stays where it was.
    Later the same day (WHY§1877, WHY§1878): V1 to V4 are built on wip/b28: the client, the mixer and the sound output, the
    core's side, the page Text-to-speech with its try and the folder of recordings; a whole talk is said aloud in the
    stand-in game, and its pages keep the voice's time. V0's first run on the owner's PC taught the check and the client a
    kind of server they didn't know. Next: the first package with voices.
    Later the same day (WHY§1883, WHY§1884): the second check spoke, in the sample's own voice; the words wait up to two
    seconds for theirs, and the page has a button that makes and opens the recordings' folder.
    The first package with voices, 0.1.0-prealpha.11 with GraceUI 0.2.173, went to the owner that evening: 31 cases of
    the stand-in game pass on it.
    After it: `names.txt` beside the recordings says how a name is said, and the Docs page has a guide on voices.
    Later the same day (the owner's evening with prealpha.11): the try spoke, and the merchant didn't, for a switch
    had been overlooked. Voices are now on as soon as a speech server is given, and the log gives a reason with each
    answer that is not asked for aloud (WHY§1896). V5 becomes the tab Voice samples (O270): everybody's recordings
    listed from the player's own game with words and length, one picked by EldenNet and changed by the player.
    Later (2026-12-26, engine 76741684, WHY§1924): the reader finds the recordings in the files, and the engine asks it
    for them in the background; both are tested on an invented game. Next: the tab itself, then the owner's game.
    Later the same day (WHY§1941, WHY§1942, WHY§1946): the tab is built: the list, hearing one, choosing one, and a sentence
    spoken from a recording out of the files, all through the page in the stand-in game. The owner's second hour with
    prealpha.11 passed all nine steps, with a voice of their own file; the real ones come with prealpha.12.
    Later the same day (WHY§1949, WHY§1950): 0.1.0-prealpha.12, with GraceUI 0.2.176, is with the owner: everybody's
    voice out of the owner's own game, chosen on the tab. The reader has run on invented files alone so far; this
    session is its first on the real ones.
    After it (WHY§1954): V6 is begun: Lore read all stored replies for what sounds badly, and the rules are built. A
    word or two are said with the next sentence, dots stand only where they pause, and no growl is spelled. "Try it"
    speaks in a character's own voice. Left of V6: the names an ear finds wrong.
    Later the same day (WHY§1980): 0.1.0-prealpha.13 has four steps for the ear, each a question whose answer holds hard
    names, put to four people of the game.
    After the owner's evening with it (WHY§1989): all of it passed. Nine people whose recordings the game has stayed
    without a voice, for one file of talks was never read, and a foe known by its health bar had no body to match. Both
    are mended.
    Later the same day (WHY§2012): the guide still had none, for her recordings went to somebody else by the number of
    the talk that says them. Mended for prealpha.15.
    Later the same day (engine wip/b32, WHY§2037): Voice samples has a character say any words the player writes there
    (Say it), so a name and its spellings can be heard at once, where the plan was a voice check outside the game.
    Later (2026-12-27, engine wip/b33, WHY§2062): a line that nobody asked for waits up to twenty seconds for its
    voice, and a sentence that ran on or came out silent is asked for once more. The owner had read a guide's line and
    not heard it.
    Later the same day (O278, WHY§2070; engine wip/b34): the lists of people find somebody by a name not told yet, or by
    the name of our file where they are listed by how they look, and still show the first one alone. Three pages beside
    this one have it too: Custom voice samples, Named NPCs and Conversations. For the package after prealpha.18.
    Later the same day (WHY§2075; engine wip/b34): in prealpha.18 a guide's voice came seconds after her words. LIKELY
    from a sample said very slowly: the choice looks at that now, and one that keeps making lines late is replaced by
    itself. For the same package. Left: the owner's ear.
    Later the same day (engine 9a373d3a): both are with the owner in 0.1.0-prealpha.19, with a step for each.
    Later the same day (WHY§2082; engine wip/b34): her first and third words came fast, the second never: the server ran
    past the line's end. The cause was ours, a short opening joined to the sentence after it. Each sentence is asked for
    by itself now, and the exchange of a recording by itself is out again, since it rested on the wrong cause.
    Later (2026-12-27, engine wip/b34): the search at the top of the menu finds people as well, on Named NPCs and on
    Voice samples (GraceUI 0.2.190).
    Later the same day (engine 6059aba0): both are with the owner in 0.1.0-prealpha.20.
- b Voice files of the player's own for each character, and a voice for the player [active]
  - refs: O277, O270, O267, GraceUI:DESIGN§7.2
  - gives: the owner's wish of 2026-12-26 (proposal 0022): a drop zone for each character on Voice samples, for WAV, MP3,
    XWM and FUZ; the player on the same list, whose typed line is said before its answer is heard. For the package after
    prealpha.15.
    Later the same day (WHY§2022): the folder, the choice of the best stretch, the page and the player's spoken line are
    written, with their tests. Left: reading the files in the reader's own program, and the drop zone, which waits for
    GraceUI 0.2.184.
    Later the same day (WHY§2030): the whole way runs in the stand-in game, from the browser's drop zone to the voice in
    use, for a character and for the player. Left: a file that can't be opened for a moment is never lost (Quarry), the
    guide (Support), GraceUI 0.2.184 on its main branch, and Windows' own decoder with a real XWM or FUZ, which only
    play can show.
    Later the same day (WHY§2031): each character has the button Open the folder, as the owner had asked, and a sound
    file put there by hand is taken while their page is open. The guide's first form is in, and a player's line is said
    once whoever answers it (Support).
    Later the same day (WHY§2032, WHY§2033): built whole. No file of the player's is written over or lost when it can't
    be read or copied in just then (Quarry), GraceUI 0.2.184 is on its main branch and pinned, and prealpha.16 carries
    it all to the owner, with a step for each part. Left: what the owner finds, a real XWM or FUZ first of all.
    Later the same day (WHY§2042, WHY§2043): the owner played it. A real XWM is read, the folder works, and the player's
    own line is said and waited for. By the owner's word the files become one collection with a page of its own, from
    which a character is given a voice, with a switch and a Remove. Left: GraceUI 0.2.185's window to choose in and its
    file names, OGG files (Quarry), and a real FUZ.
    Later the same day: OGG files are read, and the window to choose in is wired in; a list that an older EldenNet moved
    aside is taken again, and no file's name can use up the numbers (Quarry). Left: GraceUI 0.2.185 on its main branch,
    the package, and what the owner finds.
    Later (2026-12-27, engine ebe7d4a7, WHY§2058): 0.1.0-prealpha.17, with GraceUI 0.2.185 from its main branch, is with
    the owner: the page, the window to choose in, the switch and Remove, and nine steps. Left: what they find, and a
    real FUZ.
    Later the same day: the owner played it, and "all the NPCs worked with custom voice sample". Left: a real FUZ.
    Later the same day (O277's note, WHY§2083; engine wip/b34): with prealpha.19 in hand, the owner wants every recording
    sent under its character's name, the player's as Tarnished. Built, for the next package. A server that keeps the
    first recording under a name goes on with it after a change: the guide says so.
    Later the same day (engine 6059aba0): with the owner in 0.1.0-prealpha.20.

### S17.3 Later [idea]

- refs: DESIGN§13
- S17.3.a The director: after a stretch of silence, one NPC within range is handed a subject [idea]
- b Acts and gestures through the seams, with GraceUI's Acts page [idea]
  - refs: O41
- c The typing freeze after spike S5, and the save redirect hook [idea]
  - refs: O9, O6
- d Native talk, native line ids and hook sources: spikes S9 and S10, H1 to H3, the hooks with EldenNet's own library (O65) [idea]
  - refs: DESIGN§16.1, O65
- e Code plugins through EldenNet's published interface, a preview first, in the plugin cluster outside the game or detached, and a hook service for them only if one is needed [idea]
  - refs: O68, O69, O70, docs/proposals/0001-plugins.md
- f A sandbox for plugin hosts, as an option, after a spike on Windows and under Proton [idea]
  - refs: O72
- g Followers: characters who travel with the Tarnished, on the companion layer every bio carries, once actions open [idea]
  - refs: O85, O46
- h The recall gate: candidate memories gathered in code, one picked by a decision call, behind the Recall seam [idea]
  - refs: MEM§4.5, DESIGN§13, WHY§99
  - gives: Later (2026-12-27, O283): merged into S12.1.f, which recalls without a gate at first; a gate comes back only if
    the measure there asks for one.
- i 3D renders of an NPC's, a place's or an object's model for the journey's steps, after alpha [idea]
  - refs: O213, O73, O74, O75, WHY§1122
  - gives: the owner's priority for a step's picture, put after alpha (O213): a render of the model where one applies,
    the in-game capture otherwise (S14.3.e). It needs the devkit to read models and textures from the player's install,
    a renderer of our own, and a decision on keeping the images on the PC, which the devkit's limits do not allow today.
