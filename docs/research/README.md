# Research notes

These notes are the evidence base for the EldenNet design ([../design/DESIGN.md](../design/DESIGN.md)). They were written in November 2026, against Elden Ring patch 1.17.2 (exe 2.7.2.0) and SkyrimNet beta30-rc2.

Read the two summaries first. The numbered notes hold the detail and the sources.

## SkyrimNet: what it does with Skyrim and what we can borrow

| Note | Topic |
|---|---|
| [00-summary](skyrimnet/00-summary.md) | **Start here.** How SkyrimNet works, its design principles, a 44-row pattern catalogue (copy / simplify / defer / drop for EldenNet), lessons from its open bugs, default numbers and the licensing boundary |
| [01-architecture](skyrimnet/01-architecture.md) | Runtime architecture, subsystems, threading, configuration, LLM job slots, content library, APIs |
| [02-conversation-pipeline](skyrimnet/02-conversation-pipeline.md) | One conversation turn from start to finish: input, audience, speaker selection, prompt layout, streaming, commit, scheduler |
| [03-prompts-and-characters](skyrimnet/03-prompts-and-characters.md) | The template system, decorators, how character bios are structured, generic bios, filters |
| [04-memory-and-knowledge](skyrimnet/04-memory-and-knowledge.md) | Event log, memory generation and recall, diaries, world knowledge, identity, save timelines |
| [05-events-perception-triggers](skyrimnet/05-events-perception-triggers.md) | Game events, perception, triggers, combat speech, the Papyrus/ESP layer |
| [06-speech-ui-dialogue](skyrimnet/06-speech-ui-dialogue.md) | TTS/STT, audio, lip sync, subtitles, chat overlay, how it works with vanilla dialogue |
| [07-actions-decisions-gamemaster](skyrimnet/07-actions-decisions-gamemaster.md) | Actions, decisions, GameMaster, thoughts, and the extension seams EldenNet should keep |
| [08-skyrim-engine](skyrimnet/08-skyrim-engine.md) | The Creation Engine under an AI NPC mod, and how each feature maps to Elden Ring |

## Elden Ring: engine, modding, design and feasibility

| Note | Topic |
|---|---|
| [00-summary](eldenring/00-summary.md) | **Start here.** Skyrim vs Elden Ring, a feasibility matrix, the recommended stack, the rejected alternatives, the hard problems ranked by risk |
| [01-engine-internals](eldenring/01-engine-internals.md) | Engine lineage, tasks and threads, singletons, the character system, text (FMG), event flags, talk scripts (ESD), saves, patch level |
| [02-modding-ecosystem](eldenring/02-modding-ecosystem.md) | EAC and offline play, the me3 loader, fromsoftware-rs, overlays and input, patch churn, licences, community climate |
| [03-dialogue-and-presentation](eldenring/03-dialogue-and-presentation.md) | How Elden Ring talk works (ESD, TalkParam, TalkMsg, Wwise), lip movement, presentation options for LLM dialogue |
| [04-game-design-and-world](eldenring/04-game-design-and-world.md) | NPC taxonomy, talk codes, questline flag blocks, tone statistics, bark vocabulary, lore primer, spoiler risks |
| [05-game-state-and-events](eldenring/05-game-state-and-events.md) | Which state and events a mod can read (player, location, time, characters, combat, flags, menus) and how robustly |
| [06-prior-art](eldenring/06-prior-art.md) | Mantella, CHIM, SkyrimNet and others; Elden Ring precedents; lessons on latency, memory, setup friction and model defaults |
| [07-world-and-quest-leads](eldenring/07-world-and-quest-leads.md) | World-stage flags (endings, story, legacy dungeons, Great Runes, map swaps, Radahn's star, the Erdtree and the ash), boss-kill flags, the v1 personas' flag blocks, related quests and what spike S6 must settle |
| [08-game-data-sources](eldenring/08-game-data-sources.md) | Where the roster's game ids can come from: online datasets, DSMapStudio, Smithbox and the tools around them, with their licences and AI policies; which files hold which ids; how our tools read Smithbox's exports (O55), and the question of how far they go before the blueprint |
| [leads/boss-leads.json](eldenring/leads/boss-leads.json) | The bosses' leads (O59, roadmap S6.3.p): the characters in boss slots of the dungeons and the open world (442 placements, 179 maps) from DataPiler's jobs en-0007 and en-0010 to en-0012, and the 269 character names no NpcParam row uses from en-0008, with each slot's likely bar names by the model pattern of WHY§47. Numbers only, every lead unverified until EldenNet checks it in game |
| [leads/named-census.json](eldenring/leads/named-census.json) | The named characters' census (O59, roadmap S6.3.q): each of the 213 name numbers with its NpcParam rows (team and type numbers), every placement of those rows (map, entity, talk id, model), the talk groups and maps it appears in, and its boss slots, from DataPiler's jobs en-0013 and en-0014. With the talk ids' map-suffix and talk-group patterns. Numbers only, every lead unverified |
| [leads/npc-flags.json](eldenring/leads/npc-flags.json) | The named characters' flag blocks (O59, roadmap S6.3.r): 55 blocks keyed by their first flag, with status, questline-stage and progress-step flags and 6 endings, from FromSoftSaveManager (Apache-2.0) at a pinned commit. Numbers only, with slugs of ours; every lead unverified |
| [leads/roster-names.json](eldenring/leads/roster-names.json) | The name check's list (O59; WHY§1478): for 78 profiles, by our own ids, which of the name numbers are theirs (102), each with one or two words of ours that the game's own English name should hold. Our ids, numbers and words only; every lead unverified until the check on the owner's PC answers yes or no |
| [leads/bar-names.json](eldenring/leads/bar-names.json) | The bar names' check (O59, DP38; WHY§1647): for the great foes and the named bosses, the free name numbers of the model in each one's place and the words the game's own English name should hold, 171 questions in two jobs. Our ids, numbers and words only; every lead unverified until the check answers |
| [leads/bar-name-check.json](eldenring/leads/bar-name-check.json) | The bar names' answers (O59, DP38; Quarry's log y1.50, y1.55, y1.57): yes or no for the questions of `bar-names.json` and two more, in their order, for the 36 of the job en-0065 and the 19 of en-0069, from DataPiler's jobs en-0060, en-0061, en-0065 and en-0069 on game 2.7.2.0. 105 of the 108 numbers hold words that were asked about, and so do the nine that the event scripts added; the other three are on no bar. Numbers only |
| [leads/great-fights.json](eldenring/leads/great-fights.json) | The great fights EldenNet uses, as the game's event scripts have them (O59, S14.3.f; Quarry's log y1.56): for each of 72, its map, the name numbers on its bars with their characters, and the flags its fall sets, in order, from DataPiler's job en-0067 on game 2.7.2.0 (DP43). Numbers only, read in the scripts and not yet seen in play |
| [leads/great-falls.json](eldenring/leads/great-falls.json) | One flag for the fall of each of those 72 fights (S14.3.f; Quarry's log y1.114): the map, whose fall it is, the bar's name numbers, the flag, what else sets it, and whether a script ever takes it back. Read in the scripts, not yet seen in play |
| [leads/appearances.md](eldenring/leads/appearances.md) | Where the people with a voice appear (Quarry's log y1.115): Ranni and Melina place by place, then 50 others by how many places they have, each with its map, body, row and the stage that brings it out, and what the files can't settle. Read in the maps and scripts of game 2.7.2.0; numbers only, no positions, not yet seen in play but where it says so |
| [leads/grace-areas.json](eldenring/leads/grace-areas.json) | The areas the game sorts its sites of grace into (S7.12.c; Quarry's log y1.51, y1.55): for each of 54 area numbers, how many graces carry it and on which maps, counted from DataPiler's jobs en-0063 and en-0064 on game 2.7.2.0, and for the base game's 36 whether the area's name holds Engine's words (en-0066, en-0069, DP42). Counts and numbers only, no positions, every lead unverified until EldenNet checks it in game |
| [leads/name-check.json](eldenring/leads/name-check.json) | The name check's answers (O59, DP38; Quarry's log y1.14): for the 104 questions of `roster-names.json`, yes or no and how many rows carry the number, from DataPiler's job en-0047 on game 2.7.2.0. 92 of the 102 numbers hold a word the list expects. `second` has en-0048's answers (y1.19): 26 questions about the ten others and three more numbers |
| [leads/unnamed-speakers.json](eldenring/leads/unnamed-speakers.json) | O59: the 115 character rows that have a talk number and no name, each with its talk numbers, model, maps and entities, our sorting by kind, and the named people within 8 metres, from DataPiler's job en-0054 (y1.33). Numbers only, no positions, every lead unverified until EldenNet checks it in game |
| [leads/roster-rows.json](eldenring/leads/roster-rows.json) | O59's research file: the 213 name numbers NpcParam rows carry with a real name, each with its row ids (699 rows), from DataPiler's job en-0004 on game 2.7.2.0. Numbers only, every lead unverified until EldenNet checks it in game |
| [jobs/](eldenring/jobs/) | DataPiler's job files en-0001 onwards: the roster's counts and leads (WHY§12), and the boss routes (WHY§36). Our own data: operations and numbers, no game text |

## Method and ground rules

- **Evidence labels.** FACT means taken from a primary source. LIKELY means several weaker signals agree. SPECULATION or INFERENCE means our own reasoning. Every report ends with a review or verification log from an independent fact-checking pass.
- **SkyrimNet.** We studied only what SkyrimNet openly ships and documents: devkit docs, readable content (prompts, YAML, SQL migrations), Papyrus sources, the MIT-licensed API headers, the public repository and public web pages. Nothing came from inspecting its compiled files. These notes reuse none of SkyrimNet's prompts, templates, bios or code; they record ideas and published numbers (see [skyrimnet/00-summary §7](skyrimnet/00-summary.md)). Since 2026-11-07 SkyrimNet's author has approved EldenNet building on SkyrimNet (EldenNet `CLAUDE.md`, Licences).
- **Elden Ring.** Facts about the game come from public modding sources (fromsoftware-rs, The Grand Archives CE table, Smithbox/Paramdex, ESDLang, me3 and others), cited inline. No FromSoftware files are stored in this repository.
- **Time-sensitive.** Patch levels, tool versions, licences and community policies were current on each note's research date (2026-11-06; 2026-11-08 for 08-game-data-sources). Re-check them before relying on them.
