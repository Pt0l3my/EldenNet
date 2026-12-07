# Proposal 0011: Vision, a job of its own, on SkyrimNet's OmniSight logic

**Status: proposed 2026-12-07 by the Engine session; O214 decided the same day (§6): the groundwork now (§4), the
build within alpha (§5), and a player's pictures sent where the player chooses, asked once before a cloud send.**
It answers the owner's direction of 2026-12-07: "Vision will be an essential AI job that will be part of EldenNet.
Because we want NPCs to be able to see, and EldenNet in general to be able to tell what places, NPC, objects look
like, and what is visually going on in scenes." and "I intended vision to be a separate LLM job, like dialogue,
action, decision (target selector), etc. Take a look at SkyrimNet's Omnisight and how it works. The LLM does vision
jobs separately and the smart system injects correct picture descriptions into dialogue prompt." A bare §n is a
section of this proposal; NPC is the design document of NPCs and dialogue, ARCH the architecture, PAGES the pages,
SN01 to SN08 the research notes on SkyrimNet. Where this text and the designs differ, the designs hold.

## 1. What changes

The `vision` slot, reserved since O88 with "none is designed yet", becomes a job of its own: a model that is shown a
picture of the game and writes what it sees, never on a reply's path. What it writes is kept, one description for each
thing seen, and the prompts that need it read the kept text, as they read memories and knowledge: the dialogue model
never sees a picture. This reverses the research's first verdict on OmniSight (SN00 row 44, "Drop: cost and latency;
would need renderer capture"): GraceUI's capture service (its D369, ABI 1.17) is the renderer capture, and describing
each thing once and keeping it holds the cost down, as SkyrimNet does.

## 2. SkyrimNet's OmniSight, and what EldenNet takes

From the research notes (SN01, SN03, SN05, SN08 §8) and Skyrizz's static reading of SkyrimNet's DLL and base prompts
(Beta25; its capture changed in Beta26 and was not read again):
- **A slot of its own.** OmniSight's calls go on a `vision` slot with its own model, temperature and sampler; a
  template per kind (`describe_actor`, `describe_scene` and others), each asked for a plain description. Its
  presets name image-capable models (one of them the same family as a dialogue candidate of ours).
- **What it describes.** Actors (on a key, or the player on a held key), worn items (rendered on a transparent ground,
  four views), locations (a background worker), books, and the current scene (one, shared, taken when the player opens
  a chat or presses the voice key). An actor's description is physical alone: face, body, clothing; never posture,
  mood, personality, background or the name.
- **Kept and reused.** One row per kind and identity in the playthrough's database, deduplicated by a hash of the
  picture's content; identical items described once; a description stays until the next capture, and an actor is never
  captured again on its own. The player may lock, edit (which locks), refresh or delete a description on a page.
- **Into the prompts.** The current scene goes into every NPC's dialogue prompt under one heading ("what you currently
  see"); an actor's description takes the bio's appearance for the speaker and the one addressed; worn items, a
  location's description and a book's reach the prompts that ask for them.

EldenNet takes the logic and the structure: the slot, a describe call per kind, one kept description per identity with
its content hash, the page's lock, edit, refresh and delete, and the two routes into the prompt (the scene for every
NPC, an appearance for the speaker and the one addressed). It writes its own prompts from this design (O84). It does
not take: a capture key as the only way in (EldenNet's moments are known, §3.3); items on a transparent ground (a
render needs the devkit's model reader, after alpha, S17.3.i); the nude branch; or a debug line that logs a prompt with
its picture (PV rules: no picture and no description in a log).

## 3. EldenNet's vision job

### 3.1 The slot

`vision`, in ARCH §11.4's table as every slot: its own provider, model and fallback, unset meaning "same as dialogue".
Provisional budgets, measured by the bench (§4.3) before they ship: about 300 tokens out, temperature 0.2, 20 s
(60 s local), one retry, and on failure nothing is kept and every prompt carries what it had. Its calls run in the
background, as the memory job's do, and **a reply never waits for one**: a talk that starts before its scene is
described is answered with what is kept.

### 3.2 What is described

| Kind | Key | What is asked | Kept |
|---|---|---|---|
| `npc` | the persona's id, or a generic character's kind | Face, build, clothing, armour and what is carried, as seen; about 80 words | Until refreshed |
| `tarnished` | a hash of the equipment set worn | The Tarnished's look as seen now; about 50 words | One per set seen |
| `place` | the place's id from the game (the map's region or area) | The place's look: ground, light, buildings, what stands out; about 60 words | Until refreshed |
| `scene` | none: one, the newest | What is going on: who is where, doing what, by their look and position alone; about 60 words | Replaced at each look |

Items and readable texts wait for the devkit's renders (S17.3.i). A journey step's picture (O213) may be described as a
`scene` of its own moment for its details, when the job has room.

### 3.3 When

- `scene`: when a talk starts (the talk key, or an NPC starting one) and the view is open, at most one a pacing
  interval (a setting, provisional 20 s), so a run of talks shares one.
- `npc`: the first time a character is in a talk and in view with its box on the screen; never again on its own.
- `tarnished`: when the equipment set changes and the Tarnished is in view; a set seen before is not asked again.
- `place`: the first time a place is entered with the view open (no menu, no loading screen, no fight).
- Never while EldenNet is paused, in a menu, in a loading screen, with the game's view hidden, or above the job's
  share of the provider's rate (the queue drops the oldest `scene` first).

### 3.4 The picture

GraceUI's capture: the game's frame taken before any overlay GraceUI knows of draws (so no chat box, panel or other
overlay is in it; the game's own HUD is). `scene` and `place` take the whole frame; `npc` and `tarnished` a crop of
the character's box on the screen, from the camera's view matrix (`camera.view`, `view.matrix`, WHY§960) and the
character's position and height, padded, never under a sixteenth of the frame (D369's clamp). The longest side is
capped at 1,280 px, as OmniSight's default. EldenNet needs the picture's bytes for this (§4.2); they go to the
provider and nowhere else, and are not kept by EldenNet.

### 3.5 What a description may say

Visual only: what is seen, never who it is. Models know Elden Ring and may name a character, a boss, a place or an
item, or tell its story; the prompt asks for none of it, gives the model no name, and a description that holds a name
from the roster, the places or the bosses EldenNet knows, or a word of its spoiler terms, is asked again once and then
dropped. Names in prompts keep coming from EldenNet's own facts (O86's positive grounding); a description adds the
look. The game's HUD (a boss's bar, a message) is in a whole frame: the prompt asks that its text be left out.

### 3.6 Kept

In the playthrough's store, a table `sights`: kind, key, journey, the picture's content hash, the description, the
model, the play time it was made, and `locked` and `edited` flags. The picture itself is not kept by EldenNet (a
journey step's picture stays in GraceUI's store, O213). A journey's forget deletes its sights; an NPC's forget deletes
that NPC's.

### 3.7 Into the prompts (NPC §7.3)

- Block 2 (Identity): the speaker's own `npc` description beside the bio's `appearance`, which stays the authority for
  who it is; the description adds what the player's game shows.
- Block 8 (The Tarnished): the current set's `tarnished` description, after the player's own `public.appearance` where
  written.
- Block 9 (Here and now): the newest `scene` while it is fresh (within the pacing interval of play), else the place's
  `place` description; a nearby other's `brief` gains its `npc` description's first sentence.
- The blocks' budgets are set in O181's review of the whole prompt and measured with sample descriptions in the
  re-measure after Lore's M2 (C11, C14 and X1's packs), so that vision costs no measuring round of its own.

### 3.8 Pages

A page of what EldenNet has seen (its place set with the pages' owners, PAGES): each description with its kind, its
moment and its picture where GraceUI keeps one, and Lock, Edit (which locks), Refresh and Delete, as OmniSight's; on
this PC alone, private as the conversations' topics, and spoiler-gated as any page (SP1 to SP9).

### 3.9 Privacy (O214 (b))

The pictures go to the `vision` slot's provider, which the player chose. Before the first picture goes to a provider
that is not on this PC or the player's own network, EldenNet asks once: what is sent (pictures of the game, taken
before other overlays draw), to whom, and that it can be turned off; the answer is kept, and `vision.enabled` turns the
job off at any time. A local provider is not asked about. No picture or description is logged, put in a report or a bug
report, or shown outside its page (PV1 to PV8).

## 4. The groundwork now (roadmap S14.1.o)

1. This design and O214.
2. **GraceUI: a picture's bytes for its own mod.** Asked of the Grace session: a capture's encoded bytes handed to the
   mod that asked it (or a kept picture's read back by its key), on GraceUI's own thread, never the present thread,
   with D369's crop and a longest side; nothing of it is published to a view.
3. **The vision bench, V1**, as X1 was for voice: candidate image-capable models describe a set of the owner's own
   captures, kept on the owner's PC and never in the repository, scored for what is right, length, and names, story or
   HUD text that leaked; run on the owner's servers through LLM Jobrunner, in the same round as M2's re-measure where it
   can. X1's open choice of models weighs image input, so that one family may serve dialogue and vision where it passes
   both. *2026-12-07:* Jobrunner 1.4 takes text only; the owner decided that it gains image parts (O215, §7). *Later the same day:*
   it had them already, since 1.2 (§7's Later note, WHY§1139).
4. **The prompt's place for what is seen** (§3.7), in O181's review and M2's re-measure.
5. **The LLM client's image parts** (the OpenAI-compatible message content with an image), tested against the mock
   server.

## 5. The build within alpha (roadmap S15.1.e)

After the alpha build's first conversations in game and X3's latency: the `sights` store and the job's queue; `npc`
and `tarnished` with their crops; `place`; `scene` at a talk's start; the blocks of §3.7; the page; then V1's chosen
model as the presets' `vision`. Items and readable texts follow the devkit's renders (S17.3.i).

## 6. Decisions

- **O214** (2026-12-07, decided): vision is a job of its own on the `vision` slot, its descriptions injected into the
  prompts as OmniSight's are; the groundwork now and the build within alpha, after the alpha build's first
  conversations in game; a player's pictures go to the provider the player chose, asked once before a cloud send.
- **O215** (2026-12-07, decided): V1 runs through LLM Jobrunner once it gains image parts (§7); EldenNet's eval
  exports its jobpacks and keeps no live path of its own for V1. Jobrunner had them already, so V1 runs on 1.5.1 (WHY§1139).
- Provisional until V1 and the build: the slot's budgets, the word counts of §3.2, the pacing interval of §3.3 and the
  1,280 px cap.

## 7. V1 through Jobrunner (O215)

V1 runs as X1 did: EldenNet's eval exports its items as jobpacks, the owner runs them in LLM Jobrunner on the owner's
own servers, and the eval imports Jobrunner's `results.jsonl` to score them. Jobrunner 1.4 takes a message's content
as text only and a jobpack of at most 2 MB (WHY§680), so the owner decided that it gains image parts (O215,
2026-12-07). What EldenNet asks of it, for whoever changes it (Jobrunner's own maintainers decide its form; this is
what V1 needs):
1. **A new format number** (jobpack/2), so that a Jobrunner that predates it refuses a V1 jobpack rather than sending
   it without its pictures.
2. **Pictures beside the jobpack, named in a user message's parts.** A user message's `content` may be an array of
   parts: OpenAI's text part, `{"type": "text", "text": ...}`, and a picture part naming a file in a `pictures` folder
   beside the jobpack (or in its zip), such as `{"type": "picture", "file": "v1-place-003.jpg"}`. A name is short and
   plain (letters, digits and hyphens, then `.jpg` or `.png`), never a path; each file is a JPEG or PNG by its first
   bytes, at most 4 MiB, at most four to a message. The 2 MB cap stays on the JSON alone.
3. **Sent inline.** When it sends a run, Jobrunner replaces each picture part with OpenAI's image part,
   `{"type": "image_url", "image_url": {"url": "data:image/jpeg;base64,..."}}`, in its place among the text, which
   every OpenAI-compatible server takes (llama.cpp with its projector loaded, Ollama, LM Studio, vLLM). A server or
   model that cannot see answers with an error, which is that run's error.
4. **Results without pictures.** Where the results keep a run's messages, a picture part stays as the jobpack wrote it
   (its file name), never its bytes; nothing else in a result line changes, so EldenNet's import reads them as it reads
   X1's.
5. **Nothing of a picture leaves the PC but to the owner's own servers**: no log, cache or upload of its bytes.

EldenNet's half, once Jobrunner's form is settled: the set (`tests/v1/`: the kinds of §3.2, each with its prompt),
exported with the owner's captures taken from a folder on the owner's PC that the export names (never from or into the
repository), and the import that counts length, names, story and HUD text that leaked, with the Engine session's
reading of what is right, as X1's questions were read (O142).

**Later, 2026-12-07 (WHY§1139).** Jobrunner already takes what V1 needs. Its jobpacks have carried picture parts since
1.2: inline data URLs, sent in place, named in results by their type, size and SHA-256. A cloud card takes one only as
the owner allows. Items 2 and 3's file beside the jobpack, and so item 1's new number, are not built. V1's
jobpacks are jobpack/1 with the captures inlined, each under the 2 MB cap, and its import matches a picture by its
SHA-256. Items 4 and 5 hold as written.
