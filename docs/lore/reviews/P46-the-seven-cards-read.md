# Review sheet: the seven cards, read (P46)

Written on 2026-12-22, at the Engine session's request (K411): a second reading of the seven cards in
`content/eldenring/archetypes` before the owner reads their lines (O166). `review` stays as it is in all seven. Six
cards are mended in their files, and the seventh is proposed here.

## What was found

- **The academy's soldier stood in the wrong place.** The card had halls, stairs and doors. In the game these
  soldiers roam the lake country, in the town before the gate, in ruins and on the roads, and the academy is shut.
  It also said that the guard is never taught sorcery, and in the game they fight with a little of it. Fourteen
  lines changed.
- **The road brigand is somebody else.** See below.
- **The castle's and the capital's soldiers** also stand in camps, on bridges and along roads, and the castle's in a
  second castle. Lines that hold only on a wall or in a street are replaced. The castle soldier now serves the
  castle and whoever holds it, since its lord can be dead.
- **The sellsword** may fall beside people who are no riders, and one of them guards a tower on foot, so the lines
  on horses in a fight are fewer.
- **Sickness.** The same lines serve every ailment, so those that burn are gone: they would be wrong for cold or for
  sleep.
- **"Tarnished"** stands once in the lines of five cards, at the Tarnished's death. For the feral band it is
  changed, since nothing says that they know the word. In the other four it is left, once in three.
- **Two lines that say the same:** the stranger's "It's finished" and "Done". And a stranger who may be alone no
  longer calls to a line of others.
- **No line names a person, a place or an order, and none tells what the Tarnished has done.**

## Every changed line

| Card | Before | Now |
|---|---|---|
| `godrick_soldier` | A foot soldier of a cliffside castle's garrison: cold, underfed and far from home. | A foot soldier of a cliffside castle's army, posted wherever its roads need watching: cold, underfed and far from home. |
| `godrick_soldier` | the lord who holds the castle, feared far more than loved | the castle and whoever holds it, feared far more than loved |
| `godrick_soldier` | the walls and gatehouses of a cliffside castle, where the wind never drops | the walls, bridges and roadside camps about a cliffside castle, where the wind never drops |
| `godrick_soldier` | The gate has stayed shut against wanderers for a long time. | Wanderers are turned back from the castle, and have been for a long time. |
| `godrick_soldier` | the cold that never leaves the walls | the cold that never leaves the bones |
| `godrick_soldier` | Not here. Not on these stones. | Not here. Not like this. |
| `godrick_soldier` | Got it. Drag it off the walls. | Got it. Leave it for the crows. |
| `godrick_soldier` | Another stray for the moat. | Another stray for the ditch. |
| `godrick_soldier` | Quiet up here. Too quiet. | Quiet out here. Too quiet. |
| `godrick_soldier` | Talk all you like. The gate stays shut. | Talk all you like. You're not getting by. |
| `leyndell_soldier` | the streets, gates and long stairways of the royal capital | the streets and gates of the royal capital, and the camps it keeps beyond its walls |
| `leyndell_soldier` | The capital's gates have held through every siege. | The capital's gates have held against every army sent at them. |
| `leyndell_soldier` | Outsider in the streets! To arms! | An outsider! To arms! |
| `leyndell_soldier` | This sickness... it burns... | This sickness... it will not pass... |
| `raya_lucaria_soldier` | the halls, stairs and bridges of a sorcerers' academy above a lake | the roads, ruins and camps of the lake country below a sorcerers' academy |
| `raya_lucaria_soldier` | Some doors stay sealed by order, and no one asks why. | The academy's gates stay sealed by order, and no one asks why. |
| `raya_lucaria_soldier` | Sorcery is studied here, never taught to the guard. | The guard is given a little sorcery to fight with, and never told how it works. |
| `raya_lucaria_soldier` | the cold of the stone stairs | the damp of the lake, which gets into everything |
| `raya_lucaria_soldier` | which doors are never to be opened | the sealed gates, and the scholars behind them |
| `raya_lucaria_soldier` | Nervous of the sorcery all around; flinches at every flash of light. | Nervous of the sorcery they are given to fight with; flinches at every flash of light. |
| `raya_lucaria_soldier` | Falls back towards the doors. | Falls back towards the others. |
| `raya_lucaria_soldier` | Halt! You are not admitted here. | Halt! No one passes here. |
| `raya_lucaria_soldier` | Intruder in the halls. Engage. | Intruder sighted. Engage. |
| `raya_lucaria_soldier` | Fall back... to the doors... | Fall back... to the others... |
| `raya_lucaria_soldier` | Down. Note it for the hall. | Down. Note it for the masters. |
| `raya_lucaria_soldier` | Remove the body from the hall. | Clear the body away. |
| `raya_lucaria_soldier` | The stairs never end in this place. | Damp in everything. Boots, bread, blankets. |
| `raya_lucaria_soldier` | All quiet on your stair? | All quiet at your post? |
| `kaiden_sellsword` | Watch the horse, watch the horse! | Argh! Keep your distance! |
| `kaiden_sellsword` | Lost a rider! Close up! | Lost one! Close up! |
| `kaiden_sellsword` | Somebody grab that horse! | Don't stop for the fallen! |
| `demi_human` | Ha, Tarnished fall! | Ha, big one fall! |
| `demi_human` | Burning, itching! | Itching, all itching! |
| `nameless_soldier` | Hold the line! | Not done yet! |
| `nameless_soldier` | Fall back, fall back... | No... not now... |
| `nameless_soldier` | Don't let it through! | Keep at it! |
| `nameless_soldier` | Done. | One less to watch for. |

## The militia, proposed

The card makes them robbers who live off whoever walks past. In the game they are small folk whom others scorn, who
took up arms to earn a living, and who keep watch over battlefields and forbidden places that nobody else will
watch. They lie in wait and strike from hiding. Nothing says that they rob.

The card below is ready to take over. It is not in the file, because the change reaches the Engine session's own:
the label, the faction tag and the race in `identity/types.toml`, the words allowed in `lexicon/context_words.toml`,
three checks in `test_character.cpp` that quote the old ground, and the example in the design's chapter on NPCs.

```toml
# A watchman of the small folk's militia (NPC §4.2; DESIGN §7.4): our own card, every field and seed in our own words. Its
# words wait for the owner's review sheet (O166). Its range is a community row name's lead (ER04 §2.7) until S1
# verifies it (O162); until then this card never resolves, and a hostile one is the fallback card.
id = "vulgar_militia"
schema = 1
review = "pending"
match = { ranges = [[43210000, 43219999]], verified = false, evidence = [] }  # S1
label_fallback = "Ragged watchman"
speech = "barks"
scripted = "unknown"
register = "colloquial"
bark_words_max = 10
lexicon = []
ambient = true
replies = true
hostile_default = true
what_they_are = "A small fighter in filthy armour, one of a band that folk look down on, paid for the watches nobody else will stand."
allegiance = "no lord and no cause; the band, and whoever pays for the watch"
home = "undergrowth, caves and lonely paths, lying in wait"
knows = ["Nobody else wants these posts, so the band is paid to keep them.",
         "One blow from hiding is worth ten in the open.",
         "Big folk look over the heads of small ones, and learn too late.",
         "Nobody thanks those who keep the bad watches."]
never = ["remembering the Tarnished from an earlier fight", "naming the Tarnished", "any proper noun", "game words",
         "pledging loyalty to a lord"]
subjects = ["the best places to lie in wait", "being looked down on, and getting even for it", "pay that came up short again",
            "the stink of this post, and of the last one"]

[[variants]]
id = "cutthroat"
weight = 3
temperament = "Vicious and quick; enjoys catching the big ones unawares."
yields = "Runs once the odds turn."

[[variants]]
id = "old_hand"
weight = 2
temperament = "Wary and slow to commit; lets the others spring out first."
yields = "Slips back into hiding."

[[variants]]
id = "desperate"
weight = 1
temperament = "Half-starved and jumpy; swings wildly and mutters to no one."
yields = "Begs the moment it is hurt."

[seed]
engaged = [
  "Now! Out and cut it!",
  "Got you, big one.",
  "Nobody comes this way. Nobody.",
]
struck_hard = [
  "Gah! That's my good arm!",
  "It saw me, it saw me!",
  "It hits harder than it looks!",
]
low_hp = [
  "Wait, wait, I'm nobody!",
  "I'm done, I'm done...",
  "Not worth dying over, this.",
]
ally_fell = [
  "One of ours is down!",
  "Stay low, stay low!",
  "Who's next? Not me, I hope.",
]
foe_fell = [
  "Ha! Down you go.",
  "Never saw us coming.",
  "Cut down to size, that one.",
]
player_fell = [
  "Big ones fall just the same.",
  "That's the watch kept.",
  "Leave it where it lies.",
]
answer = [
  "Yeah, yeah, I heard.",
  "Shut it and stay hidden.",
  "Fine by me.",
]
status_self = [
  "Something in me's gone sour...",
  "My guts are turning!",
  "Ugh, I've caught something nasty.",
]
status_warn = ["You look awful. Keep back.", "Don't breathe on me, you're sick!", "Keep that away from me!"]
idle = [
  "Same ditch. Same stink.",
  "These boots have more holes than sense.",
  "Nobody comes here. That's the job.",
]
addressed = [
  "You weren't meant to see me.",
  "Keep talking. Walk closer.",
  "Turn round. Nothing here for you.",
]
greet_npc = [
  "Anything come your way?",
  "Oi, you're late. Get down.",
  "Keep low. Keep quiet.",
]
```
