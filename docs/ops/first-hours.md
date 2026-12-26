# The first hours in the game: what to look at

A sheet for the first build that talks, in the order you meet things. It says who to go to and how to get there, what to
do, what should happen, and what is worth writing down. Nothing here needs more than a keyboard and a mouse. What can be
tested without the game is tested; this is the rest, which only the real game can show.

It was written for the first builds, the last time for 0.1.0-play.7. Since 0.1.0-prealpha.8 every package brings a short
sheet of its own and shows its steps over the game, and those come first where they differ. What stays true here is who
to go to, how to get there and what should happen. **System › Status** shows the version you play.

**Installing, since 0.1.0-prealpha.12:** unpack the package into the game's folder `Game`, so that `EldenNet.exe` lies
beside `eldenring.exe` with the folders `EldenNet` and `GraceUI`, and start `EldenNet.exe`. Your settings, memories,
voices and logs stay in `%APPDATA%\EldenNet`.

**What was new in 0.1.0-play.7, all from your own evening with play.6:**

- **B and Tab are the game's again wherever you don't walk about.** A new character's name can have a B in it. EldenNet
  has its keys only in the world; on the name screen, in the game's menus, on the map, in shops and while it loads the
  game gets them.
- **Enter sends your line and the chat box goes.** The answer comes as subtitles. **B** brings the box back, with all
  that was said. If you would rather keep it open: **Settings › Interface › Keep the box open after sending**.
- **An answer stands in the box and in the subtitles at once**, as soon as it has come. It no longer goes away first.
- **It no longer goes quiet for five seconds now and then.** That is what kept B from opening three times beside Kalé, and
  lost the last line you wrote to him.
- **Every prompt opens with who the person is, by name.** Look at any call in **AI › Payloads**.
- **A greeting no longer waits behind fight lines** that are being written ahead on your own server.
- **Every row of our logs opens with the date and the time**, such as `[2026-12-25 01:29:10.685]`. `graceui.log` has the
  time alone until the next GraceUI.

**What it can't do yet:** soldiers of other lords, bandits and beasts say nothing, and nobody chats in a quiet camp: we
still have to read from your game who is asleep. The characters only talk; they do nothing else.

## Before you start

- **Beside ERSS (upscaling and frame generation).** GraceUI 0.2.176 has shown its menu beside it on your PC, frame
  generation and HDR included (2026-12-26). EldenNet's own chat box and subtitles beside it are still to be seen there.
  Where ModEngine2 loads ERSS, unpack EldenNet into the `Game` folder of the copy that ModEngine2 starts, add
  `EldenNet\eldennet.dll` there as a second entry of `external_dlls`, and start the game as you do today: EldenNet starts
  its own watcher. Copy your saves first, for only a start by `EldenNet.exe` keeps copies of them.
- Play on your own saves. EldenNet writes nothing into the game or a save, and its launcher keeps copies of the last ten.
- A new character shows the most: people greet a stranger there. A character far into the game shows whether they know
  how the land stands. One evening with each is better than two with one.
- Write one line per thing that struck you, with the time on the clock. The time is enough for us to find the rest.
- GraceUI asks the game itself whether its picture is HDR. If the menu, the chat box and the subtitles still look wrong:
  press F5, open GraceUI's own page **Menu**, section **Screen**, and set **HDR** to **Off** when they look faded or
  washed out, and to **On** when they glare.
- To send it back: **Tools › Bug report** makes the report. Its page says what is in it before you save it.
- To send the logs too: **System › Logs › Open the logs folder**, and send `eldennet.log` and `launcher.log`. Without the
  menu, press the Windows key and R, type `%APPDATA%\EldenNet\logs` and press Enter. They hold no key and nothing that
  was said. When the menu itself went wrong, send `GraceUI\user\graceui.log` as well, which is beside `eldenring.exe`.
- Two more files lie in the same folder, `requests.log` and `replies.log`: what was sent to your model and what it
  answered, your own lines among it, never your key. Send them only when it is the words you want us to see.

## Your providers

A job needs a provider and nothing else. There are five: **Dialogue** (all talk outside a fight), **Combat** (what
fighters say in one), **Target selector** (who answers when several could), **Actions** (nothing uses it yet: in this
version characters only talk) and **Memory**.

| Do | Should happen | Write down |
|---|---|---|
| At the title screen: press F5 and open **AI › Models and servers** | What you set up in the last build is still there. With nobody chosen, a server of your own that answers takes every job by itself, before any cloud service | A job with a provider you didn't want |
| Under **Your own servers**, add one by its address, with a name such as Dialogue-provider. Skip this if you have one | It does every job at once. Its row says that it answers, and the top of the page says "Dialogue is ready" | What the row or the top says instead |
| Add a second one, such as Memory-provider, if you want one. The same address may be used again under another name | It stands in the list and does nothing yet | A refusal, with its words |
| Under **Who does what**, choose Memory-provider for **Memory** | It is taken at once, with nothing else asked | A row that goes back by itself |
| Only if you like: under **Advanced** there, type a name for a job's model | The logs and **AI › Payloads** show the job's calls under that name. Left empty it is the job's own title, such as `dialogue` | |
| If you give each job a provider of its own on a proxy: leave temperature, top-p and top-k unset there for **Memory** and **Target selector**, and thinking off | EldenNet asks for a cool head for those two and a warmer one for fight lines. A provider's own settings go over that, and memories then come out freer than they should | |
| Press **Try every job** | Four lines, each with its time. Actions has none. A server that answers only to the names of its own models gets the right one by itself | The words of a line that fails |

## Who, where, and how to get there

Each step below names the person. This is where they stand, by the names on the game's map.

| Who | Area | Nearest grace | The way from it | Not there? |
|---|---|---|---|---|
| White Mask Varré | Limgrave, where the tutorial cave lets you out | The First Step | He stands beside the grace | He leaves much later in the story |
| Merchant Kalé | Limgrave, inside the ruined Church of Elleh | Church of Elleh | He sits by his fire, a few steps from the grace. On foot from The First Step: straight north, a minute or two. A golden knight on a horse rides that road: keep to the trees and go round him | He never leaves |
| Melina | Comes to you at a grace | Gatefront, by the ruins on the road north of the Church of Elleh | Rest there, and she makes her offer. Afterwards: stand by any grace with nobody else near and press **B** | She has not come yet: rest at another grace in the open |
| Roderika | Stormhill, in a hut beside the road up to Stormveil Castle | Stormhill Shack | From Gatefront follow the road north, uphill, through the stone gate; the hut is by the road after it. She sits inside | Roundtable Hold, by the fire: she moves there once you reach Liurnia |
| Castle soldiers | Limgrave, in the camp among the Gatefront Ruins | Gatefront | The camp is beside the grace, on both sides of the road. Five or six of them walk or sit there | They are back whenever you have rested |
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
| Make a new character and give it a name with a **B** in it | The letter is typed. No chat box opens | Any key that still doesn't reach the game, and on which screen |
| Finish the setup, with the self-test | A verdict on your model's speed | The verdict |
| Play on as you would, and fight something | The game feels as it did before | Any hitch, and what was on screen |
| Look at **System › Performance** | EldenNet's own tasks stand within their budgets | A task marked over its budget |

## 2. The first talk

Two people are enough here: **White Mask Varré** at The First Step, then **Merchant Kalé** in the Church of Elleh. Kalé is
the one to take your time with.

| Do | Should happen | Write down |
|---|---|---|
| New character, at The First Step: walk up to Varré, press **B** and ask him where you should go | He points you along the light of grace, to Stormveil Castle | Any other counsel |
| At the Church of Elleh: walk up to Kalé | A hint shows the talk key within a few seconds | How long it took, and how close you were |
| Press **B**, ask him something, press Enter | The box goes, and the first words come as subtitles within about two seconds, three at most | An answer that felt slow; a box that stays |
| Press **B** again while he is still speaking | The box is back, and his whole answer stands in it already | An answer that is missing there, or that comes only when the subtitles have ended |
| Ask what he sells, then about the road | An answer from the land, short, in his own voice | Words nobody there would use; a thing he can't know |
| Ask him: "What is that howling in the woods?" (you need not have heard it) | He tells you of somebody who howls in the Mistwood, and how to call him down | Whether you would have known where to go. It is Mistwood Ruins, in the wood in east Limgrave; nearest grace Mistwood Outskirts |
| Ask him of a name and misspell it, such as "storm veil" or "godrik" | He takes it for the name you meant: Stormveil, Godrick | A name he took for another |
| Ask Kalé of something late in the story, such as Radahn or the burning of the Erdtree | He turns it his own way, or tells it as hearsay | A thing told that has not happened yet: the worst fault there is |
| Go off a good way, come back, stop three or four steps from Kalé and say nothing. Wait ten seconds | He greets you first, in one short line at the foot of the screen | Nothing said after a minute; a line over one of the game's own; the same greeting twice |
| Answer him within ten seconds with **B** | The talk goes on from his line | An answer that knows nothing of it |
| Ride or run past him without stopping | He says nothing, or his line comes while you are still near | A line that comes when you have long gone |
| Walk away in the middle, with the box open | The talk ends by itself and the box goes | A box that stays |
| Come back to Kalé later and ask what you spoke of | He remembers, roughly | A memory of what never happened |
| Once you have taken Melina's offer at Gatefront: stand by any grace with nobody near and press **B** | She answers there, and knows that you agreed | An offer she makes a second time |

Listen, here and later, for two faults that read well and are still faults: goods offered that Kalé does not have, and
customs or tales nobody in this land has. The words are enough; we look up the rest.

**Mended since the last build, and worth a second look:** Kalé offered rope, lamp oil and boots, which he doesn't
sell; and of the people of these first hours only Varré could tell you where to go. He has the whole list of his goods
now, and so have Patches, Gostoc and Iji.

## 3. In a fight

The soldiers in the camp among the **Gatefront Ruins** (Limgrave; grace: Gatefront, right beside them) are the first who
speak in a fight. Their lines are written beforehand by the model that does **Combat**, some minutes after you have first
seen one of them; until then they use lines of ours.

| Do | Should happen | Write down |
|---|---|---|
| Walk into the camp and let them see you | One of them calls out, in a few words, at the foot of the screen | Nothing at all through a whole fight; two who speak at once |
| Fight on: hit one, let one hit you, bring one down | Now and then a line that fits what just happened. Never a stream of them | A line that fits nothing, or one that comes long after |
| Rest at Gatefront, come near again, and stop 10 to 20 m from a soldier who hasn't seen you. Press **B**, type a few words, press Enter | He answers, in one line | No box, or no answer: how far off you were |
| Look at **AI › Models and servers**, under **Combat lines** | A row for the castle soldiers once you have met one, with how many of their lines are written. **Write lines now** hurries them | A row that stays empty |

And with the people:

| Do | Should happen | Write down |
|---|---|---|
| At the Church of Elleh, open the chat box with Kalé while a soldier or a wolf from outside is after you | The box closes at once, and what you had typed is there when you open it again | A box that stays, or a key that went to the wrong place |
| Talk with Kenneth Haight on his ruin (east Limgrave), then fight the demi-humans below him, and ask him about it | He knows that there was a fight, and how it ended | A fight told wrongly |
| Beat Margit on the bridge before Stormveil Castle (Stormhill; grace: Castleward Tunnel, and the way out of it up to the bridge). Then open **History › Events** | A line "Won a great fight" | "Left a great fight" or "A great fight ended" after a win |

## 4. Where several people are

They may speak to one another now, a line and an answer, seldom. What can be tried at once is whom you reach. The first
place with several of them in one room is the Roundtable Hold (grace: Table of Lost Grace), in the round room: Brother
Corhyn stands there, and D once he has come.

| Do | Should happen | Write down |
|---|---|---|
| Stand between two of them, press **B**, and say something meant for one, by his trade or his name | The one you meant answers | The wrong one, and what you had said |
| Walk up to one of them and stand still for a minute or two, with no menu open | A greeting after a few seconds, and perhaps two of them who exchange a word | Nobody who greets you; lines that never stop, or that nobody there would say |
| Type **@** in the chat box | A list of those who can hear you | Somebody who is missing, or who isn't there |

## 5. The pages

| Look at | Should show | Write down |
|---|---|---|
| **Encyclopedia**, on a new character | What anyone could know. Nothing hints that there is more | A page that gives something away |
| The same, after you have reached the Church of Elleh, and after you have beaten Margit on the bridge before Stormveil Castle (grace: Castleward Tunnel) | The new text on that subject | A text that should have opened and did not |
| **Characters › Journey** | The people met, and the steps you have seen | A step you have not reached |
| **History › Memories** | What each of them kept | What is wrong, and what is missing |
| **AI › Payloads** | One line a call, with its time in colour | The slow ones: job and time |
| **Settings › General** | A switch that turns EldenNet off and on, and **Run setup again** | A line of theirs that still comes while it is off |
| The dashboard with the game closed (`eldennet-dashboard.exe`) | The same pages from your saves, which close by themselves when the game starts | A page that says something else than in game |

## 6. The first roads

Four roads begin early, and each asks something else of the people on it. Take them as they come.

| Do | Should happen | Write down |
|---|---|---|
| Talk with Roderika at the Stormhill Shack, and again at the Roundtable Hold, by the fire, once she has moved there | She speaks of the place she is in now | Her words, if she still speaks from the shack |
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

And with a character who has had a first answer from the doll **Miniature Ranni** (under Liurnia; grace: Ainsel River Main,
where the row Talk to Miniature Ranni stands in the grace's list):

| Do | Should happen | Write down |
|---|---|---|
| Stand anywhere with nobody else near, and press **B** | Ranni answers from the doll, and knows what you have done for her | No box, or words from before that talk |
| Walk on for a minute or two without a menu | She may speak by herself | Her in a talk that is somebody else's |

## What we already know of

- No voices. Text only, in English.
- People say nothing of poison, frost and the like yet.
- Nobody sees what you wear. That comes with vision, within the alpha.
- Someone you strike may not know that it was you.
- Only the castle soldiers of Limgrave speak in a fight. Great foes, bandits and the rest come one kind at a time, and so
  do those you call to your side before a great foe: their lines are written, and wait for a check that they never talk
  over the game's own.
- Ranni in the doll speaks up too often in this build, every two minutes or so. The next one gives her a longer pause, with
  a setting of its own.
- The picking of who answers reads each person's first impression, whatever has happened since. If the wrong one answers
  you late in the story, that is the likely cause, and we want to know.

## For us: what each part settles

| Part | Settles |
|---|---|
| 1 | S4's keys, ARCH §12.4's first rows, the frame budget with a model answering |
| 2 | S3's `approach` with the observer passed (WHY§1748), the 5 s of quiet, the reply times of DESIGN §16.3, O235's rule in play |
| 3 | The castle soldiers' card in play, S7's records, the pacing's defaults, NPC §9.7's reach |
| 4 | Roadmap S13.2.h and n: the wrong pick (WHY§1330), the crowded feed, rare greetings (WHY§1380) |
| 5 | PAGES §4.6.11 and SP1 to SP9 with real flags |
| 6 | O236: how often someone who has moved still speaks from the old place, and whose step matters most |
| 7 | O209: researched numbers that are wrong are mended in the data alone |
