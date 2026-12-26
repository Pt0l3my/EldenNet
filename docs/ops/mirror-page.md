# The page on the mirror site

**Set aside.** EldenNet is published on GitHub alone for now (the owner, 2026-12-26; O22's later note), so nothing here
is to be done and the owner has nothing to review. It is kept for the day that changes: read the site's rules anew then,
and hold the text against the release, whose launcher installs EldenNet by itself since O271. The words on what is made
with AI serve the release's page on GitHub as well.

GitHub is where EldenNet is published and signed; Nexus Mods was to be a mirror, with an AI disclosure (O22). This page
holds what the mirror's page needs: the site's rules on AI, the choices to make on its form, and the text to paste.

## The site's rules on AI

As its help pages "AI Policy Changes 2026" and "File Submission Guidelines" said on 2026-12-25. They were read through
a web search's extracts only, as the site takes no automated reader: **read both again on the day of publishing**, for
their exact words.

- Since 2026-11-03 every new upload has to say whether generative AI was used to make, edit or process any of its files
  or the page's own text. The new parts of the rules are enforced after 2027-01-02; the disclosure itself already is.
- There are three tags. **AI-Generated Content**: AI made most of the code, or of the interface, voices, dialogue,
  translations, music or other assets. **AI Media**: for such media. **AI Assisted**: led by its developer, with limited
  use of AI; its page has to name the AI tools, say which of their output is in the mod, and show the development's
  history. A tag chosen wrongly is changed by the site, and may be acted on.
- A program that connects to the internet is refused unless the mod can't work without it, and updating itself is no
  such reason.
- On 2026-12-26 a search found the voices named under the first tag, and none of the site's rules on a voice modelled on
  a game's own actors. EldenNet ships none, but a player's speech server can make one from the player's own game (O270).
  **Ask the site before publishing**, and read what the game's publisher says of it.

## What to choose

| On the form | Choose | Why |
|---|---|---|
| The AI tag | **AI-Generated Content** | Most of the code and texts were written with an AI assistant, and the characters' lines are written by a model while you play. AI Assisted would claim less than is true |
| Permissions | As the MIT licence gives: use, change and share, with its notice | The code is on GitHub under it |
| Requirements | None: GraceUI is in the package | EldenNet brings the one it is pinned to |
| Files | The release's own zip, unchanged, and its SHA-256 from `SHA256SUMS` in the file's description | The mirror carries the same file as GitHub |

To be filled in by the owner alone, when publishing: the names of the AI tools, if the form or the rules of that day ask
for them, and the links to GitHub.

If the site asks about the internet connection: EldenNet sends a player's line to the AI provider that player chose, by
their own address and key, which is what the mod is for. It has no telemetry, never updates itself, and connects to
nothing else.

## The text

> **EldenNet: talk with the people of the Lands Between**
>
> Walk up to a character, press a key and write what you want to say. They answer in text on screen, each in their own
> way: they know who they are, where they are, what goes on around them and how far their own story has come, and they
> remember you.
>
> **This mod uses AI, in three ways.**
>
> - *While you play*, what the characters say is written by an AI model that you choose: a cloud service with a key of
>   your own, which may charge for it, or a model on your own PC or home network. It can be wrong or strange. EldenNet
>   comes with no model and does nothing until you choose one.
> - *In its making*, most of EldenNet's code, its characters' profiles and its texts were written with an AI assistant,
>   under its author's direction and review. The whole history is on GitHub, in the open.
> - *Only if you set it up*, they also speak aloud: a speech server of your own, on your PC or in your home, says the
>   words in a voice made after a recording, one of your own game's or one you give it. Without a server nobody speaks.
>
> The download holds no AI voices, pictures or music, and nothing of the game: no text, sound or picture. What EldenNet
> needs of the game it reads from your own copy, on your own PC, and it sends a recording nowhere but to your own speech
> server.
>
> **What goes to your provider:** the lines you write to a character, and what that character knows of the moment.
> Nothing goes to us or to anybody else, there is no telemetry, and your key stays on your PC. The guide on privacy, in
> the menu under Docs, says exactly what.
>
> **What it does**
>
> - A free conversation with the characters who have a profile, whenever the game lets you meet them in peace.
> - Memories: each character keeps their own of you, and you can read them, and make them forget.
> - Short lines from soldiers, wanderers and others in a fight and out of it.
> - A menu on F5, and the same menu in your browser.
> - Spoilers kept: characters know only what your own journey has come to.
>
> **What it doesn't do:** it never changes the game or your save, and the characters do nothing but talk.
>
> **Offline only.** EldenNet starts the game without Easy Anti-Cheat and works only while you are alone in your own
> world. Never take a save you played with mods into online play. To play online again, start the game from Steam as
> usual.
>
> **You need** ELDEN RING on Windows, at a version EldenNet knows (System › Status in the menu says so), and an AI
> provider.
>
> **To install:** unpack the download into the game's folder `Game`, so that `EldenNet.exe` lies beside `eldenring.exe`.
> Start Steam and run `EldenNet.exe`: it shows a few notices, copies your saves to a safe place and starts the game. F5
> then takes you through the rest.
> README.txt in the package has the whole of it, and how to remove EldenNet again.
>
> **Credits.** EldenNet is free software under the MIT licence. Its engine follows the logic and structure of
> SkyrimNet, whose author, Min, permits EldenNet to build on it. EldenNet is not SkyrimNet, and not affiliated with or
> endorsed by FromSoftware or Bandai Namco.

Before it is published, hold every sentence of it against the release: the characters who speak first, the builds the
game may have, and whether a player's own language is read are each as that day's version does them.
