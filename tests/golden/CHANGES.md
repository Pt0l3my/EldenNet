# Golden files: changes

Every golden file (`<route>.events.jsonl`) changes only with an entry here naming the route and the file's new hash,
which `eldennet-engine golden update` prints; `golden check` fails without it (ARCH §8.12, DESIGN C12). Newest first.

The three routes of v0.1 are synthetic, from `tests/scenarios/`: our own routes, names and numbers, no game data. A
recording of the owner's game becomes a route of its own the same way (`golden update <file>.ensnap.jsonl`), once a
redacted recording may be committed (S10.2.d).

Since 2026-12-04 a move of the pages' goldens (`tests/pages/golden/`, `tests/pages/browser/`) and of the fixture states'
`tests/pages/<state>/topics.json` is recorded here too, with its reason. They carry no hash: their own checks
(en_pages_preview, en_pages_browser and the space's fixture test) compare the files whole.

- 2027-01-02 the states' `topics.json`: "How long a reply may be" is the 111th setting, one number for everybody, and
  a character has a switch for a limit of their own beside the number (O289).
- 2027-01-02 the states' `topics.json`: "Buy and sell from the floating screen in one go" is the 110th setting, off as
  shipped (O286's note of 2027-01-01, 0024 §12).
- 2027-01-02 `tests/pages/golden/{settings.interface,tools.report,tools.report.world}-1920x1080.txt`, the browser's text
  of the closed game and the states' `topics.json`: a screen beside somebody has nothing to do with the chat box any more
  ("Beside them in the world" has three values, "Only with its key" as shipped), and "Always turned to me" is the 109th
  setting (the owner's notes on prealpha.26, 0024 §12).
- 2027-01-01 `tests/pages/golden/settings.interface-1920x1080.txt`: the chat box's text size is a number from 5 to 20, on
  a slider, in place of Small, Medium and Large (the owner's notes on prealpha.25); drawn by GraceUI 01829fc, which
  becomes 0.2.203.
- 2027-01-01 `tests/pages/golden/behaviour.conversation-1920x1080.txt`: People turn to you when they speak, in place of
  while you talk, and its help (the owner's notes on prealpha.24, O261).
- 2027-01-01 `tests/pages/golden/{settings.interface,tools.report,tools.report.world}-1920x1080.txt` and the browser's
  text of the closed game: the two size settings with their small pictures (0024 §10), 108 settings in the report, and
  the chat box's width of 35 at first, for a box of three quarters; drawn by GraceUI 0.2.201.
- 2027-01-01 topics.json of the six states: two more settings, the chat box's Size and Size beside them (the
  owner's fifth point, 0024 §10). The drawn pages follow with the GraceUI that shows a small picture beside the slider.
- 2026-12-28 `tests/pages/golden/{behaviour.conversation,docs,settings.interface,tools.report,tools.report.world}-1920x1080.txt`,
  the browser's text of the closed game and topics.json of the six states: two switches, People turn to you while you
  talk (O261) and Answer the game's lists and questions in your own words (O286), each left out of a build that can't do
  it; the guides say that EldenNet changes nothing in the game unless such a switch is on; drawn by GraceUI 0.2.197.
- 2026-12-28 `tests/pages/golden/{settings.interface,tools.report,tools.report.world}-1920x1080.txt` and the browser's
  text of the closed game: The screen beside them, on Settings › Interface (`offers.screen`, 0024 §4), and the guides'
  words on it and on a merchant's goods (keys, privacy); drawn by GraceUI 0.2.196.
- 2026-12-27 `tests/pages/golden/{settings.interface,tools.report,tools.report.world}-1920x1080.txt`, the browser's text of
  the closed game and topics.json of the six states: What you can ask of them, on Settings › Interface (O285), and the
  guides' words on it (keys, privacy, what is sent).
- 2026-12-27 `tests/pages/golden/*` whose pages show History › Memories, Behaviour › Awareness or Tools › Report, the
  browser's texts and topics.json of two states: a memory's row begins with what it is about (WHY§2102), the bigger
  search model's card (0023 R7), the provider guide's words on when a memory is asked for; drawn by GraceUI 0.2.193.
- 2026-12-27 topics.json of the six states: `search.model`, the bigger search model's state on Behaviour › Awareness
  (0023 R7), and that page's new setting.
- 2026-12-27 `tests/pages/golden/*` whose pages show History › Memories or Behaviour › Awareness, and topics.json of the
  six states: memory recall (O283). A character's memories are all listed, with how much each matters to them, a search
  over their words and subjects and two filters; Matters stands beside Edit and Delete; and Awareness has Memories in a
  reply.
- 2026-12-27 `tests/pages/golden/*` (all 56): the menu's search says that it finds people too, drawn by GraceUI
  0.2.190's viewer (GraceUI D508); `history.memories*` has Edit beside Delete on each memory (its D511) and one more
  sentence, and the graph's floor on `characters.journey` stands as that version draws it.
- 2026-12-27 `tests/pages/golden/{characters.named,characters.named.world,history.memories,history.memories.world}` and
  their kin at 1920x1080, `history.conversations*`, `home.world`, and topics.json of `world` and `off_game`: History ›
  Memories has a row for each thing a character remembers, with Delete (O282). The fixture's people have more to
  remember, and one of them a last talk of her own, which Conversations, Named NPCs and Home show too. The privacy
  guide's part on memories is new.
- 2026-12-27 `tests/pages/{banner,multiplayer,off_game,starting,title,world}/topics.json`: `search.people`, whom the search at the
  top of the menu finds (GraceUI's D508).
- 2026-12-27 `tests/pages/{banner,multiplayer,off_game,title,world}/topics.json`: some rows of the lists of people hold a
  member `also`, what else somebody may be looked for by (O278). No column names it, so no page's golden moved.
- 2026-12-27 `tests/pages/golden/voice.samples-1920x1080.txt` and `tests/pages/world/topics.json`: the row that the page
  opens on, the player's own, has its data in the fixture now; and Say it stands in a section of its own, How it
  sounds, which is there only while a voice is in use (Grace's GR174).
- 2026-12-26 `tests/pages/golden/*`, `tests/pages/browser/*` and topics.json of the six states: GraceUI 0.2.185. A button
  that can't be used now is drawn half as strong and says why under the mouse; and Voice has the page Custom voice
  samples, with one collection for everybody, while a character's page has one of them, or none (O277). What is in use
  is told once somebody is chosen in the list, and not as three empty lines before.
- 2026-12-26 `tests/pages/golden/{voice.samples,voice.tts,voice.tts.world}-1920x1080.txt`: the line under the title of
  Voice samples speaks of the player's own files too (O277).
- 2026-12-26 `tests/pages/world/topics.json`: a character's page on Voice samples has their own folder, with the
  button that opens it (O277).
- 2026-12-26 `tests/pages/golden/voice.samples-1920x1080.txt`: the player stands first in the list, under Yourself,
  and the block of files is there once somebody is chosen (O277).
- 2026-12-26 all six states' `topics.json`: the headings of the guide to voices, which has the player's own voice files,
  a voice for themselves and the voices folder as parts of their own (O277).
- 2026-12-26 `tests/pages/world/topics.json`: Voice › Voice samples has the player first, under Yourself, and one
  character with two files of the player's own, one of them in use (O277).
- 2026-12-26 `tests/pages/golden/*` (35 pages): GraceUI 0.2.183. A page longer than the display has a scroll bar at its right
  edge, and a Related link to a page of GraceUI's own shows only where that page is there, by its name (Interface, First
  light): the preview has EldenNet's pages alone.
- 2026-12-26 `tests/pages/browser/off_game.txt`, `tests/pages/golden/docs-1920x1080.txt` and topics.json of all six states:
  Tools › Devkit says where EldenNet's own texts share six words on end with the player's game (Same words, by our file
  and line alone), and the first guide names Open in browser, GraceUI's button at the top of the menu (its D492).
- 2026-12-26 `tests/pages/golden/{behaviour.pacing,behaviour.speaking,settings.interface,tools.report,tools.report.world,
  voice.tts.world}`, `tests/pages/browser/off_game.txt` and topics.json of all six states: people notice, speak and hear
  from 25 metres (WHY§1988), the switch Floating Text in bold, and the guides' words on both, on Try it and on the
  dashboard's program (WHY§1990).
- 2026-12-26, tests/pages (topics.json of all six states, docs-1920x1080.txt): the guide on troubleshooting has one section on
  a menu that does not open or looks wrong, made of the two that came together here.
- 2026-12-26 `tests/pages/browser/off_game.txt` and `tests/pages/off_game/topics.json`: Tools › Game models lists
  EldenNet's characters by name (WHY§1930), and says whose the model shown is.
- 2026-12-26 `tests/pages/off_game/topics.json` and `tests/pages/browser/off_game.txt`: Tools › Game models draws a model
  in the game's own colours, and its pieces' table says which piece is drawn in them and which as grey clay (O78).
- 2026-12-26 `tests/pages/golden/*`, `tests/pages/browser/*` and topics.json of all six states: GraceUI 0.2.178, whose
  browser view looks as the menu in game does and grows with its window; and the guides on installing, starting and
  troubleshooting, for the launcher's window (O271), a start through a mod loader, and what to do about faded colours.
- 2026-12-26, tests/pages (topics.json of all six states, voice.samples.world): Voice samples has Try it, a sentence of
  ours in a character's own voice, and a golden of its own; the guide on installing says how a loader of the player's
  own loads EldenNet.
- 2026-12-26 `tests/pages/browser/off_game.txt` and `tests/pages/off_game/topics.json`: the page Tools › Game models (O78).
- 2026-12-26 `tests/pages/golden/*` (15 files) and `tests/pages/browser/*`: GraceUI 0.2.177 (G53) and 0.2.178. In game the mark WIP
  stands on the rail beside the pages for later versions, and one stroke and one text more on each page that shows it;
  the browser's tables have their heads in small letters, as the menu in game. The guides' new words (docs-1920x1080.txt,
  and the document's topic in all six states), and one sentence on AI › Models and servers.
- 2026-12-26 `tests/pages/golden/*` (17 files with `browser/*`): GraceUI 0.2.176, the owner's wish. Every switch has On or Off
  beside it and a grey knob while off. Nothing else moves.
- 2026-12-26, tests/pages (topics.json of all six states, voice.tts, tools.report, browser/): the page Voice samples
  (O270) and its setting, so 99 settings, a tab beside Text-to-speech and the page in the lists.
- 2026-12-26, tests/pages (voice.tts and voice.tts.world): voices are on by themselves once a speech server is given
  (O260), and the page says so. Drawn by GraceUI 0.2.173, as is the docs' page of the entry below.
- 2026-12-26, tests/pages (topics.json of all six states): the guides on installing, starting and removing EldenNet say
  where it lies now, in the game's own folder with one program beside the game (O269), and Troubleshooting has one error
  more (E15).
- 2026-12-25, tests/pages (topics.json, settings.interface, tools.report, browser/): the switch for the game's own talks
  (O267), a section of its own on Settings › Interface, off at first; a report counts 98 settings where it counted 97.
  The goldens show the page as a build has it that speaks them; the others leave the section out (space.hpp's
  described()). Drawn by GraceUI 0.2.173.
- 2026-12-25, tests/pages (topics.json, voice.tts and voice.tts.world, docs): names.txt, the player's own list of how
  names are said (WHY§1890): the page counts its names or says how to write one. A twelfth guide, on voices, and the
  guides on the start, providers, privacy and troubleshooting say what voices are and what they send, where they said
  that there are none. Drawn by GraceUI 0.2.173.
- 2026-12-25, tests/pages (topics.json, voice.tts and voice.tts.world new, tools.report, browser/): Voice ›
  Text-to-speech (O260), a page of its own where a word on a later version stood: the switch and the volume, the address
  with Try it, the recordings with the button that opens their folder. A report counts 97 settings where it counted 92.
  Drawn by GraceUI 0.2.172.
- 2026-12-25, tests/pages (topics.json of world and multiplayer, system.performance): what each frame with words over
  people's heads costs (Floating Text, O257), with its limit, beside the reader's and the core's steps; the page no
  longer says that nothing of EldenNet's runs in the game's frame. Drawn by GraceUI 0.2.172.
- 2026-12-25, tests/pages (topics.json with characters, history.memories.world, browser/): Memories tells what the
  last talk left somebody with (MEM §2.4), and says how long a keepsake stays in words, "Passing", "A long while" or
  "Never forgotten", where a number stood.
- 2026-12-25, tests/pages (topics.json, behaviour.conversation, behaviour.speaking, behaviour.pacing, docs): the guides
  tell of the chat box with nobody near (O255) and of Floating Text (O257). "Talking distance" is "Greeting distance",
  since it only says when somebody speaks to the player first; its shortcut moves from Conversation to Speaking up.
- 2026-12-25 the page `system.logs`: what Pack all logs does in the browser, which saves the file, and in game, where its
  folder opens (O258). Drawn by GraceUI 0.2.171, which moves nothing else.
- 2026-12-25, tests/pages (topics.json, ai.models, behaviour.conversation, behaviour.speaking, docs, browser/off_game.txt):
  the settings of three batches at once, 92 where there were 88. AI › Models' Combat lines says that a fighter's line
  comes one at a time (O262); Behaviour has the time between a companion's thoughts and the switches for those who speak
  from a stone or from ashes; the guide on providers says what a fight asks for. Drawn by GraceUI 0.2.171's builds.
- 2026-12-25, tests/pages (topics.json, settings.interface, characters.journey, settings.general, tools.report,
  browser/off_game.txt): Floating Text (O257). Settings › Interface has its section, with the size, the height and the name beside the switch that was
  "Lines above heads"; the pages under it move down; 88 settings where there were 85. Drawn by GraceUI 0.2.170, which
  moves nothing else here.
- 2026-12-25 the pages: System › Logs packs every log into one file (O258): its new section and its description, on the
  page and on the cards and the search that show it, and the Docs' step on sending the logs.
- 2026-12-25 the pages: Settings › Interface has one setting more, "Keep the box open after sending" (O253), and the
  two pages that count the settings say 85.
- 2026-12-25 `characters.named-1920x1080.txt` and `topics.json` of the states with characters: what drafting sends is said
  in fewer words, and one manner's name is shorter: both were cut short on the Steam Deck at the menu's largest size.
- 2026-12-24 every state's `topics.json`: the troubleshooting guide has one heading more, E14, EldenNet's own files
  incomplete (roadmap S10.3.a).
- 2026-12-24 `boss-attempts` fnv1a64:aaaed6dd09aec6b4: the header's `rules_hash` alone, for team 48 among the hostile
  teams of `world.toml` (WHY§1771). No event moved.
- 2026-12-24 `camp-skirmish` fnv1a64:c7e15542623da08e: the header's `rules_hash` alone, for the same rule. No event
  moved.
- 2026-12-24 `road-and-gate` fnv1a64:6ad7b275e1539bc5: the header's `rules_hash` alone, for the same rule. No event
  moved.
- 2026-12-24 pages `ai.models`, `behaviour.reactions`, `behaviour.speaking`, `characters.types`, `docs`,
  `history.memories`, `settings.interface`, `setup`, `system.traces` and `tools.monitor`: GraceUI 0.2.168. A line of
  small text no longer ends in one short word alone: its last two words stay together. No text changed.
- 2026-12-24 pages `settings.general` (new), `settings.interface`, `settings.developer`, `setup`, `tools.report` and
  `docs`, the browser's text of the pages, and every state's `topics.json`: Settings › General, first in Settings, with
  "EldenNet on" (`enabled`) and Run setup again, which left Interface (PAGES §4.5; roadmap S15.2.b). The settings have
  one key more, with its words; two guides say where the switch and the setup are; the top bar's Quick switches hold
  the shortcuts PAGES gives them.
- 2026-12-24 every page golden: the menu's rail has five entries more, the pages for later versions, each tagged "WIP":
  AI › Director, Voice › Text-to-speech and Speech-to-text, Map, Behaviour › Acts (the owner's G7 and G24; roadmap
  S15.2.b). Voice and Map were in the page data with no page, so the rail left them out. No page's own content moved.
- 2026-12-24 every state's `topics.json` with a character of the player's own (multiplayer, world): the document has one
  field more, What they learn later, each truth with the turn of the land it waits for (S13.2.e; NPC §4.7), here two
  invented turns; and What they know says "any of them". Both guides on writing a character tell of the field.
- 2026-12-24 page `ai.models` (title, banner, starting, world) and `setup`: GraceUI 0.2.166. The table of services shows
  its Models column at this width, as the first column gives way (D446); a picker with nothing to choose says why inside
  its own box and no longer in front of it (D447). In the browser a key that is set has Change beside it, not Save
  (D449).
- 2026-12-24 page `docs`, and every state's `topics.json`: a shorter title of one guide, "Installing, starting and
  updating", which was cut short on a narrow screen at the menu's largest size; and the licences name GraceUI 0.2.166.
- 2026-12-24 `boss-attempts` fnv1a64:044dd2603d0fc9d7: the header's `rules_hash` alone, for the comment on PlayerDied's
  three rules (content/eldenring/augur/world.toml): one death is told once, until the Tarnished lives again. No event
  changes: the route's one death was told once already.
- 2026-12-24 `camp-skirmish` fnv1a64:e90cb2142c214117: the header's `rules_hash` alone, for the same rule file. No event
  changes: no one but the soldiers falls.
- 2026-12-24 `road-and-gate` fnv1a64:9424520dd51b4316: the header's `rules_hash` alone, for the same rule file. No event
  changes: the Tarnished does not fall.
- 2026-12-24 `road-and-gate` fnv1a64:468b3144d13043c1: line 15 alone, NativeTalkStarted's payload gains `subtitle` (false
  there: the route shows none). The observer's record names the game's own subtitle as a second witness of a talk
  (S13.2.q).
- 2026-12-24 page `ai.models` (title, banner, starting, world), and `ai.providers`, `ai.selftest`: one page now sets up
  the providers, the player's own servers first, with a row for each job, and the other two are gone. A job needs its
  provider alone: a model's name is a title. `setup` follows, `home` names what stands in the way, and every page of AI
  has a rail two lines shorter.
- 2026-12-24 pages `ai.payloads`, `system.logs`, `system.status`, `system.traces` and `tools.report`: the calls by their
  job's title, and where the logs lie, with a button for their folder. `settings.developer` and `settings.interface`
  hold their help's new words, and `behaviour.conversation` and `content` theirs.
- 2026-12-24 page `docs`: the guides on providers, on what is private, on spoilers, and on the keys of a pad.
- 2026-12-24 `road-and-gate` fnv1a64:774e7e14283207b6: the game's own talk ends a second later, at 28 s. A talk is held for a second
  after its last sign, since the game's record names no speaker for 0.07 to 0.15 s between two parts of one talk
  (S13.2.q).
- 2026-12-23 page `characters.playthrough` (title, world): gone, its page now three tabs of `characters.named` (O239).
  The world's fixture gains the lamplighter's row, whom its two journeys have met, and `named.journey` and `met` members.
  Every page of Characters has a rail one line shorter. Somebody met whom nobody has written has no profile items any
  more (world, multiplayer).
- 2026-12-23 pages `home`, `behaviour.reactions` and `history.conversations`: GraceUI 0.2.158's columns, a setting drawn
  on its switch's row, and a conversation as a transcript. No fixture state changes.
- 2026-12-23 pages `ai.requests` (title, world) and `behaviour.combat` (world): gone with their pages (O239, the owner's
  "Change all three"). `ai.payloads` opens with the session's figures and lists every call, `behaviour.speaking` loses its
  six waits, and every page of AI and of Behaviour has a rail one line shorter. The fixture states lose `calls`.
- 2026-12-23 `boss-attempts` fnv1a64:1184ca5824287608: the header's `rules_hash` alone, for the KilledNear rule's
  comment (content/eldenring/augur/persona.toml). No event changes.
- 2026-12-23 `camp-skirmish` fnv1a64:79b3fdbf777cbed2: the header's `rules_hash` alone, for the same comment. No event
  changes.
- 2026-12-23 `road-and-gate` fnv1a64:cb1eb68cf78ce02a: the header's `rules_hash` alone, for the same comment. No event
  changes.
- 2026-12-22 `boss-attempts` fnv1a64:03c50ebe86d12fde: the header's `rules_hash` alone, since a common fighter's
  AutonomyTick goes out too (content/eldenring/augur/persona.toml). No event changes: the route loads no content, so no
  one in it has a card or a persona.
- 2026-12-22 `camp-skirmish` fnv1a64:86683c3bc28ab060: the header's `rules_hash` alone, for the same rule file. No event
  changes.
- 2026-12-22 `road-and-gate` fnv1a64:5b6b3315fb4cc580: the header's `rules_hash` alone, for the same rule file. No event
  changes.
- 2026-12-18 `road-and-gate` fnv1a64:c6d4c61104c3b29c: line 15 alone, NativeTalkStarted's payload gains `record`
  (false there: the route has no talk record). TalkSignals names the game's talk record as a talk signal beside the
  popup and the talk camera since the thirty-third read round confirmed it (WHY§1309; Engine's K192). The other two
  routes hold no native talk and do not change; no shipped rule file changed, so no `rules_hash` moves.
- 2026-12-06 `camp-skirmish` fnv1a64:557031cb392f118c: the header's `rules_hash` alone, for the PersonaAway rule
  (content/eldenring/augur/persona.toml, S14.3.a). No event changes: no persona is met, so no last-seen point.
- 2026-12-06 `boss-attempts` fnv1a64:e1637c6252cc6c22: the header's `rules_hash` alone, for the same rule. No event
  changes: no persona.
- 2026-12-06 `road-and-gate` fnv1a64:6cc8be35c6e441e4: the header's `rules_hash` alone, for the same rule. No event
  changes: no persona.
- 2026-12-04 pages `ai.payloads-1920x1080.txt`, `ai.payloads.world-1920x1080.txt`: first goldens, AI › Payloads (O183
  to O187), the chosen call as one document (GraceUI D251). At the title the self-test's JSON check is chosen (its
  settings, a response format among them and no stop words, its two messages, its answer and how it ended); in the
  world the reply still streaming is chosen (its settings, the invented lamp-mender's system prompt and the
  Tarnished's line, the Recall line streamed so far, "Ended: Not yet: waiting."). In game a code line wider than the
  block ends in an ellipsis: the response format's line, 172 characters, shows its first 102.
- 2026-12-04 pages `ai.providers` (title, starting, world), `ai.models` (title, world), `ai.selftest` (title, banner):
  the AI rail lists Payloads after Requests, so the rail's items below it move down. Nothing else moved on them.
- 2026-12-04 pages `ai.requests` (title, world): the rail as above; Requests' description is now "Every model call this
  session and what it cost. AI › Payloads shows what each one sent and received." (it said that no prompt was ever
  shown), its section's words "Newest first. A reply's text shows here once it reached the screen; AI › Payloads shows
  each call whole.", and Payloads is first in its Related. Slice 13's Recall line drawer column (Developer views only)
  is gone, but the goldens never showed it: the drawer is closed in them.
- 2026-12-04 pages `home` (title, banner, world), `system.traces` (title, world): Requests' new description, where
  each lists Requests. Nothing else moved.
- 2026-12-04 browser `world.txt`, `developer.txt`: the AI rail lists `ai.payloads`; Requests' new words as above; the
  page `ai.payloads` with the world's chosen call, as the preview shows it.
- 2026-12-04 fixtures `tests/pages/{starting,title,world,multiplayer,banner}/topics.json`: the topic `payloads` (an
  empty list while starting and on the banner) and, at the title and in the world, each call's `payload/<row>`, from
  calls_fixture.hpp's invented payloads. No other topic moved.

- 2026-12-04 `camp-skirmish` fnv1a64:f46acfe282e62804: the header's `rules_hash` alone, for v0.4's own-line edges
  (content/eldenring/augur/persona.toml: `came_near` and `autonomy_tick`). No event changes: the goldens run the core
  with no content loaded, so no character is a persona and neither rule has a subject.
- 2026-12-04 `boss-attempts` fnv1a64:5079f266abf7225a: the header's `rules_hash` alone, for the same rule file. No
  event changes: no persona, so no CameNear and no AutonomyTick.
- 2026-12-04 `road-and-gate` fnv1a64:dca206a65c4600cc: the header's `rules_hash` alone, for the same rule file. No
  event changes: no persona, so no CameNear and no AutonomyTick.
- 2026-11-29 `camp-skirmish` fnv1a64:f514cb201e4da36d: the header's `rules_hash` alone, for v0.4's bark rules
  (content/eldenring/augur/ambient.toml: `idle_near`, a card's idle check). No event changes: the goldens run the core
  with no content loaded, so no character is a card, `idle_due` is sampled for none and no IdleNear is made; the bark
  scheduler adds no event either (no card speaks, so no NpcSaid). The routes' `Engaged` squads are by card since v0.4,
  and with no card each side is still its live team, so every squad id stays as it was.
- 2026-11-29 `boss-attempts` fnv1a64:894923b6eabaa795: the header's `rules_hash` alone, for the same rule file. No
  event changes: no card, so no idle check and no line.
- 2026-11-29 `road-and-gate` fnv1a64:59b852394b093a4b: the header's `rules_hash` alone, for the same rule file. No
  event changes: no card, so no idle check and no line.
- 2026-11-27 `camp-skirmish` fnv1a64:40876fd3a9aeeeee: the header's `rules_hash` alone, for v0.3's persona rules
  (content/eldenring/augur/persona.toml). No event changes: the route has no persona, so every character stays Mute,
  no persona rule fires and every audience stays empty.
- 2026-11-27 `boss-attempts` fnv1a64:e2063ecf209e36d4: the header's `rules_hash` alone, for the same rule file. No
  event changes: no persona, so FoughtBeside finds no one beside the Tarnished at the victory.
- 2026-11-27 `road-and-gate` fnv1a64:1fa73905c65c11fe: the header's `rules_hash` alone, for the same rule file. No
  event changes: no persona.
- 2026-11-20 `camp-skirmish` fnv1a64:78bc5af4234bb149: first golden (Augur v0.1, part 11).
- 2026-11-20 `boss-attempts` fnv1a64:6bc9449712fafd59: first golden (Augur v0.1, part 11).
- 2026-11-20 `road-and-gate` fnv1a64:f591301ff2185987: first golden (Augur v0.1, part 11).
