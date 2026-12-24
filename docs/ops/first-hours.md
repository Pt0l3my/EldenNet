# The first hours in the game: what to look at

A sheet for the first build that talks, in the order you meet things. It says who to go to and how to get there, what to
do, what should happen, and what is worth writing down. Nothing here needs more than a keyboard and a mouse. What can be
tested without the game is tested; this is the rest, which only the real game can show.

It comes as `EldenNet-Play.zip`, with its own README on how to install it. This is the fourth build you get
(0.1.0-play.5; **System › Status** shows the version). Delete the old EldenNet folder and unpack this one in its place:
your settings, memories and logs lie elsewhere and stay, and the launcher puts the newer GraceUI into the game's folder.

**What this first build can do:** people answer you. Walk up to a character, press **B** and talk.

**What it can't do yet: nobody speaks first.** All of that is built, and waits for three things we still have to read
from your game: whether the game is playing a line of its own near you, whether common soldiers have such lines at all,
and who is asleep. Until then EldenNet keeps quiet rather than talk over the game. Sections 3 and 4 say what can be
tried meanwhile.

## Before you start

- Play on your own saves. EldenNet writes nothing into the game or a save, and its launcher keeps copies of the last ten.
- A new character shows the most: people greet a stranger there. A character far into the game shows whether they know
  how the land stands. One evening with each is better than two with one.
- Write one line per thing that struck you, with the time on the clock. The time is enough for us to find the rest.
- To send it back: **Tools › Bug report** makes the report. Its page says what is in it before you save it.
- To send the logs too: **System › Logs › Open the logs folder**, and send `eldennet.log` and `launcher.log`. Without the
  menu, press the Windows key and R, type `%APPDATA%\EldenNet\logs` and press Enter. They hold no key and nothing that
  was said. When the menu itself went wrong, send `GraceUI\user\graceui.log` as well, which is beside `eldenring.exe`.
- Two more files lie in the same folder, `requests.log` and `replies.log`: what was sent to your model and what it
  answered, your own lines among it, never your key. Send them only when it is the words you want us to see.

## Set up your providers (new in this build)

A job needs a provider and nothing else. There are five: **Dialogue** (all talk outside a fight), **Combat** (what
fighters say in one), **Target selector** (who answers when several could), **Actions** (nothing uses it yet: in this
version characters only talk) and **Memory**.

| Do | Should happen | Write down |
|---|---|---|
| At the title screen, before you load a character: press F5, open **AI › Models and servers**, and set **Who runs them** to **My own servers**. A cloud service that has its key would otherwise do the jobs first | The page shows your own servers alone; those you have added are still there, and one of them does every job | A server that is gone |
| Under **Your own servers**, add one by its address, with a name such as Dialogue-provider. Skip this if you have one | It does every job at once. Its row says that it answers, and the top of the page says "Dialogue is ready" | What the row or the top says instead |
| Add a second one, such as Memory-provider, if you want one. The same address may be used again under another name | It stands in the list and does nothing yet | A refusal, with its words |
| Under **Who does what**, choose Memory-provider for **Memory** | It is taken at once, with nothing else asked | A row that goes back by itself |
| Only if you like: under **Advanced** there, type a name for a job's model | The logs and **AI › Payloads** show the job's calls under that name. Left empty it is the job's own title, such as `dialogue` | |
| Press **Try every job** | Four lines, each with its time. Actions has none | The words of a line that fails: "wants a model's name" means that this server answers only to the real name, which then goes under Advanced |

## Who, where, and how to get there

Each step below names the person. This is where they stand, by the names on the game's map.

| Who | Area | Nearest grace | The way from it | Not there? |
|---|---|---|---|---|
| White Mask Varré | Limgrave, where the tutorial cave lets you out | The First Step | He stands beside the grace | He leaves much later in the story |
| Merchant Kalé | Limgrave, inside the ruined Church of Elleh | Church of Elleh | He sits by his fire, a few steps from the grace. On foot from The First Step: straight north, a minute or two. A golden knight on a horse rides that road: keep to the trees and go round him | He never leaves |
| Melina | Comes to you at a grace | Gatefront, by the ruins on the road north of the Church of Elleh | Rest there, and she makes her offer. Afterwards: stand by any grace with nobody else near and press **B** | She has not come yet: rest at another grace in the open |
| Roderika | Stormhill, in a hut beside the road up to Stormveil Castle | Stormhill Shack | From Gatefront follow the road north, uphill, through the stone gate; the hut is by the road after it. She sits inside. **She can't answer you there in this build**: our mistake, mended in the next one | Roundtable Hold, by the fire: she moves there once you reach Liurnia, and there she does answer |
| D, Hunter of the Dead | Stormhill, on the road east to Summonwater Village | Summonwater Village Outskirts | On the road just west of the village | Roundtable Hold |
| Knight Bernahl | Stormhill, in a hut north of the gate and east of the castle | Warmaster's Shack | Inside the hut, by day only. At night a dangerous foe stands there instead: rest until morning | Volcano Manor, once you have joined it |
| Kenneth Haight | East Limgrave, up on a ruin that bridges the road | Mistwood Outskirts, or Third Church of Marika: he is on the road between the two | Follow the road until somebody shouts from above. Clear the demi-humans round the ruin first | On top of Fort Haight, after you have taken it and spoken to him again |
| Fort Haight | South-east corner of Limgrave | Fort Haight West | The knight on the battlements is the one to beat | |
| Irina | Weeping Peninsula, by the road | Bridge of Sacrifice | Cross to the south end of the bridge: she sits by the road just past it | She is gone for good soon after you have reached Castle Morne |
| Edgar | Weeping Peninsula, on the ramparts of Castle Morne | Castle Morne Lift | He sits on a bench high on the ramparts, at a corner tower: up the ladder, along the wall, up the stairs | Beside Irina, after the castle's great foe is beaten |
| Roundtable Hold | Not on the land: you are invited there | Table of Lost Grace | Travel there by the map | Melina asks you, some graces into the game |

## 1. The first ten minutes: does it start, and does it stay out of the way

| Do | Should happen | Write down |
|---|---|---|
| Start with the launcher | The title as always, and no banner: the first build said there that it "could not confirm this is an offline solo session", which was its own mistake | Any banner's words, or the launcher's message with an E and a number |
| Press F5 at the title | The setup opens the first time; the menu after that | A press that also did something in the game |
| Move the mouse in the menu | One cursor, the menu's own: the game's is gone while the menu is open | Two cursors, or a game that follows the mouse |
| Press Alt and Tab with the menu open | The menu stays drawn in the game's window, so a screenshot shows it | A menu that goes, or keys that do nothing once you are back |
| Load your character, open the menu and look at the lamp | "Ready to talk" some seconds into the world, once a model is set up | "Still waiting": a part of the game can't be read. Send the logs, they name it |
| Finish the setup, with the self-test | A verdict on your model's speed | The verdict |
| Play for five minutes and fight something | The game feels as it did before | Any hitch, and what was on screen |
| Look at **System › Performance** | EldenNet's own tasks stand within their budgets | A task marked over its budget |

## 2. The first talk

Two people are enough here: **White Mask Varré** at The First Step, then **Merchant Kalé** in the Church of Elleh. Kalé is
the one to take your time with.

| Do | Should happen | Write down |
|---|---|---|
| New character, at The First Step: walk up to Varré, press **B** and ask him where you should go | He points you along the light of grace, to Stormveil Castle | Any other counsel |
| At the Church of Elleh: walk up to Kalé | A hint shows the talk key within a few seconds | How long it took, and how close you were |
| Press **B**, ask him something, press Enter | The first words within about two seconds, three at most | An answer that felt slow |
| Ask what he sells, then about the road | An answer from the land, short, in his own voice | Words nobody there would use; a thing he can't know |
| Ask him: "What is that howling in the woods?" (you need not have heard it) | He tells you of somebody who howls in the Mistwood, and how to call him down | Whether you would have known where to go. It is Mistwood Ruins, in the wood in east Limgrave; nearest grace Mistwood Outskirts |
| Ask Kalé of something late in the story, such as Radahn or the burning of the Erdtree | He turns it his own way, or tells it as hearsay | A thing told that has not happened yet: the worst fault there is |
| Walk away in the middle | The talk ends by itself | A box that stays |
| Come back to Kalé later and ask what you spoke of | He remembers, roughly | A memory of what never happened |
| Once you have taken Melina's offer at Gatefront: stand by any grace with nobody near and press **B** | She answers there, and knows that you agreed | An offer she makes a second time |

Listen, here and later, for two faults that read well and are still faults: goods offered that Kalé does not have, and
customs or tales nobody in this land has. The words are enough; we look up the rest.

**Mended since the last build, and worth a second look:** Kalé offered rope, lamp oil and boots, which he doesn't
sell; and of the people of these first hours only Varré could tell you where to go.

## 3. In a fight

Nobody says a line of ours here yet, neither soldiers nor great foes, and a call to a soldier gets no answer. Two things
can be seen all the same:

| Do | Should happen | Write down |
|---|---|---|
| At the Church of Elleh, open the chat box with Kalé while a soldier or a wolf from outside is after you | The box closes at once, and what you had typed is there when you open it again | A box that stays, or a key that went to the wrong place |
| Talk with Kenneth Haight on his ruin (east Limgrave), then fight the demi-humans below him, and ask him about it | He knows that there was a fight, and how it ended | A fight told wrongly |

## 4. Where several people are

They don't speak to one another yet. What can be tried is whom you reach. The first place with several of them in one room
is the Roundtable Hold (grace: Table of Lost Grace), in the round room: Brother Corhyn stands there, and D once he has
come.

| Do | Should happen | Write down |
|---|---|---|
| Stand between two of them, press **B**, and say something meant for one, by his trade or his name | The one you meant answers | The wrong one, and what you had said |
| Type **@** in the chat box | A list of those who can hear you | Somebody who is missing, or who isn't there |

## 5. The pages

| Look at | Should show | Write down |
|---|---|---|
| **Encyclopedia**, on a new character | What anyone could know. Nothing hints that there is more | A page that gives something away |
| The same, after you have reached the Church of Elleh, and after you have beaten Margit on the bridge before Stormveil Castle (grace: Castleward Tunnel) | The new text on that subject | A text that should have opened and did not |
| **Characters › Journey** | The people met, and the steps you have seen | A step you have not reached |
| **History › Memories** | What each of them kept | What is wrong, and what is missing |
| **AI › Payloads** | One line a call, with its time in colour | The slow ones: job and time |
| `requests.log` and `replies.log`, in `%APPDATA%\EldenNet\logs` | Every request and every answer of this time, and in the files with `.1.` those of the last time | Nothing: keep both beside your notes. They hold what you typed, so read them before you send them |
| The dashboard with the game closed (`eldennet-dashboard.exe`) | The same pages from your saves, which close by themselves when the game starts | A page that says something else than in game |

## 6. The first roads

Four roads begin early, and each asks something else of the people on it. Take them as they come.

| Do | Should happen | Write down |
|---|---|---|
| Talk with Roderika at the Roundtable Hold, by the fire, once she has moved there. Not at the Stormhill Shack: see below | She speaks of the place she is in now | Her words, if she still speaks from the shack |
| Hear Kenneth Haight on his ruin in east Limgrave; take Fort Haight (grace: Fort Haight West); go back to the ruin | He knows that it is taken, and what he wants next | What he still asks for |
| Take Irina's letter, south of the Bridge of Sacrifice. Talk to her again at once, **before** you go near Castle Morne | She knows that you took it, and waits for word of her father, Edgar | Anything she claims to know of the castle since |
| Ask Irina what she sees | Nothing: she is blind, and says so or lives by it | Anything she has seen |
| Bring the letter to Edgar, on the ramparts of Castle Morne (grace: Castle Morne Lift) | He speaks of the castle and his duty | He may not know that you brought it: that is known, see below |

**Whoever has moved:** write down the name and the place of anyone who speaks as if they were still where you first met
them. Roderika at the Roundtable Hold and Bernahl at the manor should be right now. Of the people of these first
hours three can't tell yet: D, Rogier later on at the Hold, and Edgar, who won't know that you brought him the letter.

## 7. Later in the story

With a character far on, start at the Roundtable Hold (grace: Table of Lost Grace): ask Sir Gideon Ofnir in his study, and
Smithing Master Hewg at his anvil, about the last great foe you beat. Then ask whoever lives near a thing that has
changed. Look for one thing: **does what they say match
where your story stands?** Whether something has happened is read from the game by numbers that come from research, and a
wrong number shows as a person who knows nothing of an event you have finished, or tells of one that has not come. One
line is all we need: who, what they said, and what you have done.

## What we already know of

- No voices. Text only, in English.
- People say nothing of poison, frost and the like yet.
- Nobody sees what you wear. That comes with vision, within the alpha.
- Someone you strike may not know that it was you.
- Nobody speaks first, in a fight or out of it (see the top).
- Ranni's doll says nothing yet.
- Roderika doesn't answer at the Stormhill Shack. The game gives her a body and a name of her own there, and we had
  missed it. The next build knows her.
- The picking of who answers reads each person's first impression, whatever has happened since. If the wrong one answers
  you late in the story, that is the likely cause, and we want to know.

## For us: what each part settles

| Part | Settles |
|---|---|
| 1 | S4's keys, ARCH §12.4's first rows, the frame budget with a model answering |
| 2 | S3's `approach`, the reply times of DESIGN §16.3, O235's rule in play |
| 3 | S7's records, the pacing's defaults, NPC §9.7's reach |
| 4 | Roadmap S13.2.h and n: the wrong pick (WHY§1330), the crowded feed, rare greetings (WHY§1380) |
| 5 | PAGES §4.6.11 and SP1 to SP9 with real flags |
| 6 | O236: how often someone who has moved still speaks from the old place, and whose step matters most |
| 7 | O209: researched numbers that are wrong are mended in the data alone |
