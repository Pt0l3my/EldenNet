# EldenNet

Talk with the people of the Lands Between. EldenNet lets the characters of ELDEN RING hold a conversation with you, in
text on screen, written by an AI model that you choose. It is for offline play on PC.

**Status: being tried in the game. There is no download yet.** The first release will be on this repository's Releases
page: EldenNet is published there and nowhere else.

## What it does

- **You write, they answer.** Every named character whom the game lets you meet in peace can be spoken to, in their own
  manner, with what they know at this point of your story and nothing beyond it.
- **They remember** you and what was said, from one evening to the next, and word of what changes in the land travels
  among them.
- **They speak up on their own**: a greeting, a call in a fight, a word between two of them. You set who may, and how
  much.
- **Soldiers and wanderers** know what they are and what is happening around them, and say short lines.
- **They only talk.** They take no other action, and quests, trade and fights stay the game's.

EldenNet reads the game while it runs. It changes no game file and never edits your saves. It sleeps unless the game
runs offline, without Easy Anti-Cheat, with you alone in your world.

## What you will need

- ELDEN RING on PC through Steam, on Windows. Playing under Proton or on a Steam Deck has not been tried yet.
- Somebody to run the AI model: a cloud service with a key of your own, which may charge for its use, or a model server
  on your own PC or home network.

## The way to a first conversation

1. Unpack the download into a folder of your own, outside the game's, and keep it: you start EldenNet from there.
2. Start Steam, but not the game. Run `EldenNet.exe`: it lists the copies of the game on your PC. Press **Install
   EldenNet** on the one to play with it, then **Launch**. It adds one program and two folders to the game's, `EldenNet`
   and `GraceUI` (the menu), keeps a copy of your saves and starts the game offline. **Remove** takes it out again.
3. Press **F5** in the game. A short set-up asks where your model runs, and tries it.
4. Load your character, walk up to somebody and press **B**.

The full guides are in the menu under Docs: installing and removing, keys and pad, privacy, spoilers, writing characters
of your own, and what every message means.

## What leaves your PC

What you write to a character, and what EldenNet knows of the moment, goes to the model you chose and to nobody else. It
has no telemetry, and looks for a new version only when you ask it to. Never take a save you played with mods into
online play.

## Design

- [docs/design/DESIGN.md](docs/design/DESIGN.md): the master design. §0 is the design on one page, and §19
  indexes the owner's decisions and any question still open.
- [docs/DECISIONS.md](docs/DECISIONS.md): the owner's decisions in full, one entry each (O1 onwards).
- [docs/ROADMAP.md](docs/ROADMAP.md): the one roadmap and open-items list for EldenNet and GraceUI, with its page in
  docs/roadmap/.
- [docs/showcase/](docs/showcase/showcase.md): what EldenNet is, and its menu's mock, for players.
- [docs/design/architecture.md](docs/design/architecture.md), [npcs-and-dialogue.md](docs/design/npcs-and-dialogue.md)
  and [memory-and-knowledge.md](docs/design/memory-and-knowledge.md): the detail documents.
- [docs/design/game-data.md](docs/design/game-data.md): the three kinds of game data (research, the framework's data,
  live tracing) and the map of what each feature reads in play (O57).
- [docs/design/pages.md](docs/design/pages.md): EldenNet's menu and dashboard pages, with their spoiler and privacy
  rules, which GraceUI draws (moved from GraceUI's design by its G20, 2026-11-16).
- [docs/research/](docs/research/README.md): the research the design rests on.
- [docs/design/process/](docs/design/process/): the competing proposals, the judges' scorecards and the review.

## Ground rules

- EldenNet is a standalone native DLL with its own launcher. It depends on no mod loader, but a player may load
  it from a loader they already use.
- It ships no FromSoftware files, text, params or audio. Game text is read at runtime from the player's own
  install.
- Built on SkyrimNet with its author's approval, credited as its author wishes. Our own personas, prompts and example
  content are original.
- The project is developed with AI assistance: most of its code and texts were written with an AI assistant. What the
  characters say while you play is written by the model you chose. It can be wrong or strange.

## Tools for contributors

- [BUILD.md](BUILD.md): building the engine and running its tests: on Linux (GCC, Clang), for Windows with
  MinGW-w64 under Wine and with clang-cl and xwin, and with the sanitizers and fuzz targets.
- The privacy and safety sweep, run before every push and upload, is kept in the owner's private repository.
- [tools/workplan](tools/workplan/README.md): `wp`, which reads the design and research documents section by
  section.
- [tools/gamedata](tools/gamedata/README.md): research tools the owner runs on their own Smithbox exports; they
  print numbers and counts only, never game text.

## Licence

[MIT](LICENSE). ELDEN RING is a trademark of FromSoftware and Bandai Namco. EldenNet is not affiliated with or
endorsed by them.
