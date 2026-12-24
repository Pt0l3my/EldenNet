# B88: whom the Tarnished calls to a fight

Drafted by Lore, 2026-12-24, on the Engine's word (K727, K734): what a called helper says. For the Engine to read.

## Who can be called

By the wiki's list of helpers, checked by Quarry against the game's maps and scripts (its message 61). None was seen in
play.

| Who | Called against | Has fight lines |
|---|---|---|
| Rogier | Margit | new here |
| Nepheli | Godrick; the hunter at the Albinaurics' village; Godfrey, at the end | new here |
| D | the boatman of the dead in Liurnia; the assassin in the Black Knife Catacombs | new here |
| Sellen | the academy's wolf; Jerren, in its library (see below) | new here |
| Blaidd | the knight in the hound's evergaol; Radahn | yes, S1 |
| Alexander | Radahn; the Fire Giant | yes, S1 |
| Patches | Radahn | yes, S1 |
| Melina | Morgott | no |
| Yura | the dragon on the lake | no |
| Edgar | the beast at Castle Morne | no |
| Boggart | the wyrm in the ravine | no |
| Millicent | the wyrm; the godskin at the windmills; the sentinel at the capital's gate; one more, on the mountaintops | no |
| Jerren | Radahn; Sellen | no |
| Bernahl | the godskin pair in Farum Azula | no |
| The Dung Eater | the omen in the sewers; Morgott | no |
| Devin, D's brother | the gargoyles by the falls | yes |
| Shabriri | Godfrey, at the end | no |

The four new ones are Nepheli and Sellen, whose helpers' rows Quarry found (533160124, 533340020, 533340070), and Rogier
and D, who are called early. The eight below them, and Shabriri, can follow in the same way when these four have proved
themselves. Of the characters with a profile, Tragoth, Istvan, Okina and Polyanna answer a call too, and have their
lines; Therolina does as well, and is silent.

The fight in the library is unlike the others: the two stand there with a talk of their own, and whether the Tarnished
calls one or joins one is open.

## What is written

Each has eight sets of three lines, by the rules of S1: at most ten words and two sentences, either opponent, nothing
that says whose side the speaker is on, no name, place, weather, promise or earlier meeting, and any ailment. New is the
`[companion]` table, which the pools read for a helper's own lines: how they fight, and what they are like beside
somebody. Blaidd, Alexander and Patches get that table too; without it the engine does not know that they can be called.

## The lines

```toml
[nepheli_loux]
companion.skills = "Fights with an axe in each hand, close in and without pause, and can call a thunderstorm down about her."
companion.beside = "Takes the front without a word. Says what needs doing and nothing else, and marks a good stroke with a nod at most."
engaged     = ["Axes up. It begins.", "Enough waiting. Strike.", "So. Come, then."]
struck_hard = ["Hm. That landed.", "A hard blow. I've stood harder.", "It takes more than that."]
low_hp      = ["I bleed. I do not bend.", "My arms still lift. That's enough.", "Not finished. Not yet."]
ally_fell   = ["One down. Close the gap.", "Fallen. Grieve after.", "A fighter is down. Eyes forward."]
foe_fell    = ["Down. Good.", "It's done.", "A clean end."]
status_self = ["It's taken hold. I can still swing.", "Something foul. I'll carry it.", "I'm sickening. It changes nothing."]
status_warn = ["You're afflicted. See to it.", "That has hold of you. Step back.", "Step out. Tend yourself."]
answer      = ["I hear you.", "Understood.", "I'm listening."]

[rogier]
companion.skills = "A slim rapier and glintstone sorcery together. Hangs a row of conjured blades above him, which fly at the foe by themselves."
companion.beside = "Easy company even in a fight: remarks on a clever stroke, minds where his spells fall, and makes light of his own hurts."
engaged     = ["Ah, well. Blade and spell it is.", "So much for good manners, then.", "Do mind the blades overhead."]
struck_hard = ["Ah! I felt that one keenly.", "My word, what a blow.", "Well, that has spoilt a good coat."]
low_hp      = ["Well, this is less amusing now.", "I've a little left in me yet.", "Steady, steady. The hand still answers."]
ally_fell   = ["Oh, no. That was a brave soul.", "Fallen. How very sad.", "Ah, a loss. Let's make it count."]
foe_fell    = ["There. Neatly concluded, I think.", "Well, that settles the argument.", "Rest easy. It was well fought."]
status_self = ["Something disagreeable is at work in me.", "Ah. That's not at all pleasant.", "How curious. And how very unwelcome."]
status_warn = ["You don't look at all well.", "That wants tending. Step back a little.", "Careful! It's taking hold of you."]
answer      = ["Right you are.", "I hear you perfectly.", "Of course. With pleasure."]

[sellen]
companion.skills = "Keeps well back and lets glintstone sorcery do the work: quick bolts first, heavier ones when there is time."
companion.beside = "Talks like a teacher at a demonstration: points out an opening, is short with wasted effort, and approves of good work in as few words as possible."
engaged     = ["Well, then. A practical lesson.", "Distance first. Then force.", "Now. Watch the staff."]
struck_hard = ["Careless. I let that through.", "Crude, but it arrived.", "Ugh. No finesse whatever."]
low_hp      = ["The mind holds, so I hold.", "Blood is a distraction. Nothing more.", "I have work left unfinished."]
ally_fell   = ["Gone. What a waste.", "One fewer. Adjust, and carry on.", "Down already? Fill the gap."]
foe_fell    = ["There. A proof, if you like.", "Quite finished.", "Much as I predicted."]
status_self = ["Some affliction. Note it, and proceed.", "My hands are slow. How tedious.", "Something is fouling my concentration."]
status_warn = ["You're afflicted. Treat it, quickly.", "Step away and mend yourself.", "Don't ignore that. It has hold of you."]
answer      = ["Yes, yes. I heard.", "Noted.", "Quite so."]

[d]
companion.skills = "A heavy sword swung in both hands, and the prayers of the Golden Order, which strike hardest at those who live in death."
companion.beside = "Fights as one who does a duty: steady, grave, out in front. Speaks of the law and of a clean end, and praises resolve in others."
engaged     = ["The law is with me. Come.", "Steel and prayer, then. So be it.", "My duty is plain, and so is this."]
struck_hard = ["A grievous blow. My faith is not shaken.", "I felt that. I do not yield to it.", "The armour held, and so do I."]
low_hp      = ["My strength wanes. My purpose does not.", "I am wounded, yet I keep my vow.", "Let the law judge me, not my wounds."]
ally_fell   = ["One has fallen. May they lie still.", "A true death, I pray. Stand fast.", "They are gone. Honour them in deed."]
foe_fell    = ["It is finished. Let it lie still.", "Justly ended.", "Rest, and do not rise."]
status_self = ["Some corruption has entered me. I endure.", "A foulness is upon me.", "My body falters. My duty does not."]
status_warn = ["You are afflicted, traveller. Tend to it.", "There is foulness in you. Cleanse it.", "Step back and see to yourself."]
answer      = ["I hear you, traveller.", "Indeed.", "I am with you."]

[blaidd]
companion.skills = "A greatsword nearly as long as he is tall, swung in wide, leaping strokes, with a killing cold on the blade."
companion.beside = "Few words and a wolf's patience. Goes straight for the worst of it, keeps an ear on whoever is beside him, and grunts at a stroke well struck."

[alexander]
companion.skills = "Two great fists and his whole weight behind them: he pounds, spins and rolls, as hard as fired clay."
companion.beside = "Booms with joy at every exchange, his own knocks included. Praises a fine blow, whoever struck it, and urges everyone on."

[patches]
companion.skills = "A spear, held from behind a shield as tall as he is. Pokes, hides, and keeps the way out in view."
companion.beside = "Grumbles about the odds, takes the credit for whatever goes well, and lets others go first. Talks of leaving before the end."
```

## In the files

On the Engine's word (K734) the lines stand in the seven files on `feat/lore`, with the cases of
`test_pool_persona.cpp` that count who fights. A case says who answers a call: all who fight but Varré.

Stages at which one of the new four cannot fight, or cannot be called, are marked `fights = false`, so that no line is
prepared for them: Nepheli at the Hold (three stages), Rogier at the Hold (six) and Sellen in chains, as a stone and
ruined (three). D has none: he is called both before and after he first sits at the Hold.

## Settled by the Engine (K738)

- The rows of those who come when called are bound to their personas as a form of their own, `summon`, in
  `identity/personas.toml`: such a body fights and speaks its fight lines, and holds no talk.
- A prepared batch holds the road of the stage, also for one called before they are met. No line may speak of an earlier
  meeting, a place or a name, so it stays. Lore read the roads of the eight at every stage at which they fight: none
  gives away what a stranger should not hear.
- At two of Sellen's stages, `stone_given` and `ruined`, `chat = "mute"` keeps her silent in a fight too, and she has
  no line prepared there.
