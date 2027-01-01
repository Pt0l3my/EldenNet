# What is sent to your provider

EldenNet's characters speak through an AI model that you choose, at a provider that you set up. This page says
exactly what leaves this PC, where it goes and when, and what never leaves it.

## Where your provider can be

| Kind of provider | Where your requests go | Key |
|---|---|---|
| A server on this PC | Nowhere: they stay on this PC | None, unless that server asks for one |
| A server on another PC at home | To that PC alone, by its private address, unencrypted | Never sent |
| A cloud provider | Over the internet to the provider's address, encrypted | Your key for that provider |

EldenNet sends requests only to the services and servers added on **AI › Models and servers**, which are the ones in
your providers file. Under Who does what, each job names the one that does it. A cloud provider's address must start
with `https://`, and EldenNet refuses a providers file that would send a key unencrypted to another computer.

If you have models run on your own servers, EldenNet also looks for one on this PC while that page is open: it asks
the few ports such servers use, at this PC's own address, and nothing leaves the PC. It adds the one it finds.

## When EldenNet calls a model

In this version, only for these:

- **Dialogue**: each line you send to a character, and the lines characters start themselves outside a fight. Also
  what a soldier or another common fighter answers when you call out to them and, for a type you allow it on
  Characters › NPC types, a thought one of them speaks now and then at a quiet moment near you.
- **Combat**: what fighters say in a fight. When something happens near you, such as a heavy blow, one fighter says a
  line: one short request each, at most six a minute at first (Behaviour › Pacing). New lines in a fight, on AI › Models
  and servers, turns them off. Lines are written ahead, sixteen a request, only when you ask for it there: about 200
  requests when you press Write lines now, or in quiet moments as many as you set under Combat-line batches per session
  (none at first).
- **Target selector**: when two or more characters could answer or speak, who speaks next and to whom.
- **Memory**: at a calm time in the world, what characters remember of what happened, and how it has changed them.
- **A profile's draft**, by Dialogue's provider: each time you press Draft with AI on Characters › Named NPCs or
  Characters › NPC types.
- **Try every job**: each time you press it on AI › Models and servers.
- **Model lists**: when you add a service or a server, when you paste its key, when you open AI › Models and servers,
  when you press Look again on its row, and before Try every job.

Every call waits until EldenNet has confirmed that this session is offline and solo; at the title screen only Try
every job, the model lists and Write lines now may go, and while you play with others online, nothing does.

**Actions** has a row beside these jobs, but nothing uses it yet: in this version characters only talk.

## The model's name

A provider is all a job needs. Every request must name a model, so EldenNet sends the job's own title, such as
`dialogue`, and your server answers with the model it has loaded. You can type another title for a job on AI › Models
and servers, under Who does what, Advanced: its calls then stand in the logs and on AI › Payloads under that title.
A job that you have not given a provider of its own follows Dialogue, and takes the title you type for Dialogue too.

Some providers answer only to a real name. On a server of your own, such as Ollama, EldenNet then takes the model the
server holds loaded, or else the first it lists, and asks again by itself. For OpenRouter it brings names of its own. At
any other cloud service you pay for the model you choose, so EldenNet chooses none for you: type its name as the
service writes it. Try every job says when a provider asks for one.

## What a conversation sends

Each line you send makes one request to Dialogue's provider. EldenNet may send it a second time, once, if the first
reply breaks EldenNet's own rules for a reply. While EldenNet's own choice of models does a job at a cloud provider,
and it has given no text a few seconds after a request, the same request goes to a second model there as well. Each
request holds:

- EldenNet's own instructions, the same for every character: how people speak in the game's world, and how to answer.
- The character's name, as their profile has it.
- The character's profile, as EldenNet wrote it: who they seem to be, their temperament, what they say of themselves,
  how they speak, and what they know at this point of your journey.
- Your own notes on the character, if you wrote some.
- How you appear to a stranger, if you wrote that under **You, the Tarnished**.
- What the character remembers: of you, what you told them and what they saw you do, and of the others they have
  dealings with. A name you gave them yourself is part of it.
- This conversation so far: the lines you typed, and the character's lines that were shown to you.
- The last lines of your previous conversation with this character, and what they last heard others say.
- The time of day in the game, and how hurt the character is and whether you struck them in the last few seconds.
- The entries of the character's own menu in the game, as you would see them at that moment, such as one that opens
  their wares. EldenNet reads them from your game's files. **What you can ask of them**, on Settings › Interface, turns
  this off.
- A question of the game's that waits for your answer, and its answers, as you would see them: only in a test build,
  with **Answer the game's lists and questions in your own words** on, on Settings › Interface. What you say then goes
  out once more with them, in a short request that asks which answer you mean, to Target selector's provider, or else
  to Dialogue's.
- What the character has just seen you or others do near them, such as killing a foe, and what they just heard said.
  With **They know how they are** off, under Behaviour › Awareness, the character's wounds and the fight are left out.
- The request's own settings: the model's name or its title, a length limit for the reply and similar settings for the
  model, and any extra headers or settings your providers file names for that provider.

A line a character starts themselves sends the same, with what moves them to speak in place of your line.

A request never holds your character's name, unless you type it yourself, nor your Steam name or number, your Windows
user name, a path or a file of this PC, a save, any of the game's files, a picture or a sound, another provider's key,
or EldenNet's logs.

## What a call-out, Combat and Target selector send

- **A call-out** sends the line you typed (80 characters at most); EldenNet's instructions and its card for that kind
  of fighter, with your own notes on them, if you wrote some; whether you are their foe; how hurt they are; whether
  others of theirs are near; the time of day; and what they and one of their own said there in the last minute.
- **A fighter's own thought** sends the same without a line of yours.
- **Combat** sends EldenNet's instructions, the card of that kind, or a named fighter's profile, your notes on
  them, the moment the lines are for and the lines already written for it: nothing you typed to anyone.
- **Target selector** sends the moment, with the line you typed if it is about one and the last line said to you, and a
  short description of each person who could answer or speak, without their names.

## What a memory sends

After a conversation, EldenNet asks Memory's provider to write what that person remembers, unless you only said hello,
thanks or goodbye. It asks the same for someone who overheard you, saw you do something they would remember, or talked
with another character. It sends what they saw and heard since their last memory, that memory, and a short account of
who they are. When enough has changed, one more request asks how it has changed them, and sends their memories and
profile. Neither holds anything else of your files. What comes back is kept in your character's file in saves.

## What a profile draft sends

Only when you press Draft with AI: your rough notes (400 characters at most), a few words of EldenNet's naming the
kind of profile, and the notes and subjects you have already written for that character; for a character of your own,
or for yourself, everything you have written there. It never holds the private profile of one of EldenNet's characters,
the game's text, or a name you did not type yourself.

## What Try every job and the model lists send

Try every job sends one short request for each job, fixed words of EldenNet's own, and measures how quickly and in what
form the model answers; it reads the answers and keeps nothing of them. A model list asks a provider which models it
serves. The names it answers with stand on its row on AI › Models and servers.

## What voices send

Only once you give a speech server, under Voice › Text-to-speech, and while **Spoken voices** is on or when you press
Try it there. Each sentence of an answer goes to your speech server as it is to be said, with the recording that speaks
for the character, yours or one out of your own game, and the words said in it. The recording goes along with its first
sentence, or with each, as the server asks, under the character's name, such as `Lantern Keeper.wav`, and your own
voice as `Tarnished.wav`. Neither a name of yours nor anything about this PC goes with them.

If you chose a voice for yourself, under Voice › Voice samples, what you type in the chat box goes there too, sentence
by sentence, with that voice. Without one, your own lines go to your provider alone.

A speech server is a server of your own: EldenNet takes an address on this PC or in your home network alone, and sends
to it unencrypted unless that address begins with `https://`. What it keeps of a sentence or a recording is for its own
settings to say.

## Your keys

- A key is sent to its own provider alone, in each request's header, and never anywhere else.
- It is kept in `%APPDATA%\EldenNet\config\secrets.toml`, which only your Windows user may read, or in an environment
  variable that your providers file names.
- Once pasted, it is never shown again: the pages say only whether a key is set, refused or not needed. No log, page,
  report, recording or crash record holds it.
- To change a key, paste the new one on its row on AI › Models and servers. To remove it, press Remove on that row:
  the key goes with it.
- A device you paired at home can never set or change a key.

## What your provider sees

Like any service on the internet, a cloud provider sees the network address your connection comes from, and keeps
what its own terms allow. Read your provider's terms before you use it. EldenNet cannot see or delete what a provider
keeps.

> **Note.** What you type goes to your provider. Do not type anything into a conversation that you would not send to
> that service: your name, an address, a password or anything else about you.

## What never leaves this PC

- EldenNet has no telemetry, usage statistics or crash uploads. Its only traffic is the requests above, to the providers
  and the speech server you set up, and one to GitHub that looks for a new version, by the launcher's window: once a day
  at most, and when you press its button. A tick there turns the daily one off: see
  [Privacy](doc:privacy#Looking for a new version).
- Crash records, logs, recordings and save backups stay on this PC.
- The menu in your browser loads nothing from outside this PC.

## About AI in EldenNet

- Characters' lines are written by an AI model as you play. They are not written by FromSoftware, and they can be
  wrong.
- The character profiles and EldenNet's instructions to the model are EldenNet's own writing, never the game's text.
- EldenNet itself is developed with AI assistance.

## See also

[Privacy](doc:privacy) · [Spoilers: how EldenNet keeps them](doc:spoilers) · [Getting started](doc:getting-started)
