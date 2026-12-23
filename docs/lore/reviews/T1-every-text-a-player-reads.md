# Review sheet: every text a player reads, read once as a player (T1)

Written on 2026-12-23, at the Engine session's request (K451.6d). Read: the words of
`src/en-overlay/pages/space.toml` and the ten documents of `src/en-overlay/docs/`, as they stand on `feat/engine` at
ca620b5c. Both are the Engine's, so nothing is edited here. What the texts claim was held against the code wherever
a finding rests on it.

They read well. The British spelling holds throughout, the sentences are short, and a setting nearly always says
what it does, when it counts and what it costs. The findings below are ordered by what a player would lose.

## 1. What is not so

| Where | Now | Better | Why |
|---|---|---|---|
| writing-content, "Not in this version" | **Profiles of your own** for characters EldenNet does not voice, and a profile of the character you play. | (drop the line) | The same page explains both, under "A character of your own" and "Yourself, as others see you". |
| writing-content, "Not in this version" | **Cards** for generic characters, such as soldiers and passers-by: EldenNet ships none and reads none. | **Cards of your own** for new kinds of fighter: EldenNet reads your notes on the kinds it has, and no new ones. | Seven cards ship in `archetypes/`, the page itself tells how to write notes on one, and provider.md speaks of "its card for that kind of fighter". Please check that a new card in the overrides folder is indeed not read. |
| writing-content, "Turning content off" | The file also accepts the lists `cards`, `characters`, `kb`, `triggers` and `rules` ... but in this version they turn nothing off and draw a warning. | `characters` turns off a character who has a profile but no story of their own, and `cards` a kind of fighter. The lists `kb`, `triggers` and `rules` are accepted too, but in this version they turn nothing off and draw a warning. | `read_disable` in `content.cpp` turns off both. The sentence before it, on `personas`, needs "and types of fighter" as well. |
| troubleshooting, "When a character does not answer" | `features.chat` must not be false in your settings file. | **Talk with named characters** must be on, on Behaviour › Conversation. | It has a switch on a page. Nobody should be sent to a file for it. |
| troubleshooting, the same list | within 8 metres unless you changed `range.talk_m` in your settings file | within 8 metres, unless you changed **Talking distance** on Behaviour › Pacing | The same. |
| troubleshooting, E06, E10, E11 and E12 (words of the launcher) | see the install guide | E06: drop it. E10: "allow the launcher in that software, then try again". E11: "EldenNet does not run under Proton yet." E12: keep. | The install page says nothing of folders one may not write to, of antivirus or of Proton. Only E12's advice is there. A player with no menu cannot open the page at all. |

## 2. What the privacy page leaves out

The page says "Everything is in `%APPDATA%\EldenNet`, in these folders". Two things are missing from it, and this is
the page where a gap costs trust.

| Where | Now | Better | Why |
|---|---|---|---|
| privacy, a new part | (nothing) | **Pictures of your journey.** EldenNet has a picture of the game taken at certain moments, such as a great foe's fall or the end of a talk, for History › Journey. GraceUI keeps them on this PC, they go to no provider, and forgetting a journey forgets its pictures. **Pictures per journey** on Settings sets how many, and GraceUI › Installed mods turns them off. | The page never says that pictures are taken. provider.md says only that none is sent. The Engine should name the folder, and check the sentence on forgetting. |
| privacy, the table of folders | (nothing) | a row, or a line below: `pools.sqlite`, beside the folders, holds the lines prepared for each kind of character | It is written beside `saves`, not in one of the folders listed. |

## 3. What the next batch makes stale

| Where | Now | Better | Why |
|---|---|---|---|
| getting-started, "What it does not do yet" | Nobody speaks up about a status such as poison or frost, or remarks on a foe they saw you defeat. | Nobody speaks up about a status such as poison or frost. | Once a character that saw a kill may remark on it. The two rows on Behaviour › Reactions change with it. |
| provider, "What a conversation sends" | The time of day in the game, and how hurt the character is and whether you struck them in the last few seconds. | (add) What they have just seen you do near them, such as killing a foe. | The page promises to say exactly what leaves the PC. |
| spoilers, "What the model may know" | Nothing checks a reply for spoilers, though | (when the light check is on) A light check stops a reply that names something you have not reached, but it catches only what it has a word for | Only if the owner turns it on by default. Until then the sentence is true. |
| spoilers, twice | In this version no sign has been checked yet | (drop, when the first sign is checked) | All 238 signs of the catalogue still read `verified = false`, so it is true today. |

## 4. One name for one thing

| Where | Now | Better | Why |
|---|---|---|---|
| seven places: keys (2), spoilers, troubleshooting, writing-content, Characters › Named NPCs (2) | a character EldenNet voices | a character who can talk with you | Getting started says "There are no voices: lines are text only", and the menu has an empty part called Voice. To a player, "voices" promises sound. |
| the running text of History › Conversations, History › Memories and Characters › NPC types; Home's Why; the first notice | NPC, named NPC | character, named character | The settings and documents say "character" nearly everywhere. The page names **Named NPCs** and **NPC types** may stay, since many texts point to them. "NPC lines are generated by AI" would read "Characters' lines are written by AI". |
| Tools › Bug report; troubleshooting, "Where to look first" | the menu or the dashboard | the menu, in game or in your browser | No page calls it a dashboard. Elsewhere it is "the browser view" or "the menu in your browser". |
| settings of the chat box and the log | Changes at once. | Takes effect at once. | Every other setting says "Takes effect". |
| Pictures per journey | about a tenth of a MiB, so 300 come to about 30 MiB | about 0.1 MB, so 300 come to about 30 MB | Everywhere else it is KB and MB. |
| getting-started | They remember you from one evening to the next. | They remember you from one session to the next. | The game has evenings too. The setting says "session". |

## 5. Plainer words

| Where | Now | Better | Why |
|---|---|---|---|
| the setup, a notice's title | Your saves are backed up, not separated | You play on your own saves, and EldenNet backs them up | "Separated" means nothing to someone who has not used a mod loader. |
| AI › Self-test, Verdict | Is the model fast and well-formed enough for conversation? | Does the model answer fast enough, and in the form EldenNet needs? | "Well-formed" is a word for data. The setup says it the plain way already. |
| History › Memories | What each NPC with a profile remembers of this journey, and the means to make them forget. | What each character remembers of this journey. You can also make them forget it here. | Two plain sentences. |
| History › Memories | Diaries: later version. | This version has no diaries. | It promises something. The rule of the documents is to say what is not there, with no date. |
| Characters › Named NPCs, Your notes | Over a profile of EldenNet's, a field left unset keeps EldenNet's. | For a character EldenNet wrote, a field you leave empty keeps EldenNet's words. | The old one has to be read twice. |
| Characters › NPC types | Left unset, a row follows what it inherits. | A row you leave unset follows the setting above it. | "Inherits" is a programmer's word. Please check that "above it" is right. |
| the setup, Your provider | Choose a preset, press Add the preset's provider, then paste its key. | Choose a preset, press Add the preset's provider, then paste your key for it. | A new player does not have "its key". They have to make one. |
| troubleshooting, "Messages in a conversation" | When a reply cannot be had, the character's page shows "…" instead. | When there is no reply to show, "…" stands in its place. | "The character's page" sounds like a page of the menu. |
| Tools › Workshop | Augur's events; Every kind of event Augur knows | EldenNet's events; Every kind of event EldenNet knows | Nothing a player can open says what Augur is. |

## 6. Two questions a new player will still have

**What will it cost me?** The setup says that the player pays the provider, and where each call's cost shows. It
gives no idea of size. One line would do: about how many conversations a small sum buys on the default preset. The
Engine has the figures.

**Which jobs use which model?** provider.md lists eight kinds of call. AI › Models shows five jobs. Decisions and
Profile drafts have no card, and the page does not say whose model a draft uses. One line on AI › Models would close
it.

## Counted

Six statements that are not so, two gaps in the privacy page, four that will go stale, six names and nine wordings.
Nothing in them needs a decision of the owner's, save the light check's, which waits for its test.
