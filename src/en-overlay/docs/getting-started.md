# Getting started

EldenNet lets characters of the game hold a conversation with you. You type a line; the character answers in their
own voice, in text on screen, written by an AI model that you choose. This page takes you from a fresh install to your
first conversation.

## What this version does

- The characters listed on **Characters › Named NPCs** answer when you speak to them.
- Two of them can be spoken to with nobody standing there, once your story has come to it: one at sites of grace, one
  wherever you go. Each has a switch under Companions on **Behaviour › Conversation**.
- They remember you from one session to the next. **History › Memories** shows what each remembers.
- Word of what changes in the land travels among them. **History › World** tells each change once it has come to pass,
  and which of the people you have met have heard.
- People also speak unasked: a greeting, a call in a fight, a word between two of them. **Behaviour › Speaking up** says
  who may, and **Behaviour › Pacing** how much.
- Each of them has a profile EldenNet wrote in its own words, and knows what anyone would know on first meeting them.
  [Spoilers: how EldenNet keeps them](doc:spoilers) says more.
- You can add notes of your own on how a character speaks, on the same page under **Your notes**.
- You write in a box on screen, and what characters say stands over their heads. Characters only talk: they take no
  other action.
- EldenNet reads the game and changes nothing in it, unless you turn on a switch that says it does. It never edits your
  saves.

## What it does not do yet

- Only characters with a profile hold a conversation. Soldiers and passers-by say short lines of their own, and answer
  when you call out to them.
- Nobody speaks up about a status such as poison or frost. Their rows on **Behaviour › Reactions** say so.
- Nobody speaks aloud until you give EldenNet a speech server of your own. Then they do, each with the voice your game
  gave them, as [Voices](doc:voices) tells.
- Characters speak and read English only, whatever language your game is in. Write to them in English. In a game set to
  a language with letters of its own, such as Russian, Japanese or Arabic, EldenNet shows their English names.
- A page marked WIP is for a later version. It says what is to come, and nothing on it can be changed yet.
- Playing on a Steam Deck or under Proton is not covered by this version.

## What you need

- The game on PC, through Steam. EldenNet works only offline, alone in your own world, without Easy Anti-Cheat, and its
  launcher starts the game that way.
- GraceUI, the menu and on-screen layer EldenNet draws through. It comes with EldenNet.
- Somebody to run the AI models: a cloud service, with a key of your own from that service (which may charge for its
  use), or a model server of your own, on this PC or on another PC of your home network. You can use both, and give each
  job a server of its own.

## Your first conversation

1. Install EldenNet and GraceUI as [Installing, starting and updating](doc:installing) says.
2. Run `EldenNet.exe`, choose your copy of the game in its window and press **Launch**. The first time, read the
   notices it shows before the game starts.
3. Open the menu with **F5**, at the title screen or in play. The first time, it opens on **Set up EldenNet**, a few
   short steps. To have it in your browser while the game runs, press **Open in browser** at the top of the menu. Or
   type the address yourself: it stands blurred beside that button, and a click on it shows it for a minute.
4. Under **Where models run**, choose **A service in the cloud**, **My own servers** or **Both**. For a service, paste
   your key on its row. For a server of your own, start it: EldenNet finds one on this PC by itself. For one on another
   PC of your home, give its address, as the server shows it: it takes no key.
5. Under **Who does what**, your provider does every job already: give a job to another one where you like. Then press
   **Try every job**. It takes about ten seconds, and says for each job whether its answers come, and how quickly.
6. **Combat lines** needs nothing from you: in a fight near you, one fighter at a time says a new line. **Write lines
   now** has more written ones made for when an answer comes too late. **Finish** ends the setup.
7. Load your character. When the menu's lamp reads **Ready to talk**, walk up to one of those on Characters › Named
   NPCs. When you are close, a hint shows the talk key: press **B**, type your line and press **Enter**. **Esc**
   closes the box. On a pad, hold D-pad Up and press View: [Keys and pad](doc:keys#Typing on a pad) says how to type.

You can leave the setup at any step and come back: **Run setup again**, on Settings › General, opens it. All its
choices are also on one page: AI › Models and servers.

> **Note.** Model calls wait until EldenNet has confirmed that you are offline and alone in your own world. While you
> play with others online, EldenNet pauses, and with a co-op mod loaded it stays off, even while you play alone.

## If something goes wrong

Home says what is wrong and what to do about it, and System › Status says it part by part.
[Troubleshooting](doc:troubleshooting) explains every message.

## See also

[Keys and pad](doc:keys) · [What is sent to your provider](doc:provider) · [Privacy](doc:privacy) ·
[Writing content](doc:writing-content)
