# B88: whom the Tarnished calls to a fight

Drafted by Lore, 2026-12-24, on the Engine's word (K727, K734): what a called helper says. Read by the Engine (K745):
no change.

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
| Melina | Morgott | second part |
| Yura | the dragon on the lake | second part |
| Edgar | the beast at Castle Morne | second part |
| Boggart | the wyrm in the ravine | second part |
| Millicent | the wyrm; the godskin at the windmills; the sentinel at the capital's gate; one more, on the mountaintops | second part |
| Jerren | Radahn; Sellen | second part |
| Bernahl | the godskin pair in Farum Azula | second part |
| The Dung Eater | the omen in the sewers; Morgott | second part |
| Devin, D's brother | the gargoyles by the falls | yes |
| Shabriri | Godfrey, at the end | second part |

The four new ones are Nepheli and Sellen, whose helpers' rows Quarry found (533160124, 533340020, 533340070), and Rogier
and D, who are called early. The second part, written the same day, gives nine more their lines, so that every helper
whose row is bound has some of their own. Of the characters with a profile, Tragoth, Istvan, Okina and Polyanna answer a
call too, and have their lines; Therolina does as well, and is silent.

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

## The second part

By the same rules, for Millicent, Boggart, Yura, Edgar, Jerren, Bernahl, the Dung Eater, Shabriri and Melina. A
helper's fight line is one nobody asked for, and the owner wanted none from Melina before S3 (O247); the Engine says
that S3's observer has passed (K741). Their arms were looked up on the wiki's pages. Edgar's halberd stands there for
the man he becomes, not for the castellan (LIKELY).

```toml
[millicent]
companion.skills = "A slender curved sword, quick and light on her feet. Now and then she leaves the ground and comes down in a whirl of cuts that few can stand before."
companion.beside = "Watches over whoever fights beside her, is thankful for every opening made for her, and says nothing of her own pain until it slows her."
engaged     = ["My hand is steady. Let's begin.", "I won't falter. Come.", "Forgive me. I must fight."]
struck_hard = ["Ah! That hurt.", "Oh... a cruel blow.", "I felt that. I'm still standing."]
low_hp      = ["I've borne worse than this.", "Please... a little longer.", "I won't fall here. I won't."]
ally_fell   = ["Oh, no. No, please.", "Fallen... I'm so sorry.", "Rest now. I'll fight on."]
foe_fell    = ["It's over. What a relief.", "There. It's done.", "Be at peace."]
status_self = ["I know this feeling too well.", "My body won't obey me. Not now.", "It's spreading. I can bear it."]
status_warn = ["You're unwell. Please, tend to it.", "Please, step back and heal.", "Don't just bear that. See to it."]
answer      = ["Yes. I hear you.", "I'm here.", "Thank you. I understand."]

[boggart]
companion.skills = "A heavy iron ball worn over the fist. No art to it: he walks in close and hits until the other stops moving."
companion.beside = "Grumbles the whole way and looks after his own skin first, yet stays and fights. Rough with a warning, and pleased with himself when a blow lands."
engaged     = ["Right. You asked for it.", "Eh, let's have it, then.", "Come on! I've a pot on the boil."]
struck_hard = ["Oi! That hurt!", "Gah! Watch the face!", "You'll pay for that one."]
low_hp      = ["I'm not dying for this.", "I've had worse. Not by much.", "Still on my feet, ain't I?"]
ally_fell   = ["Oh, that's just grand.", "Done for. Blast it.", "Should've kept your head down."]
foe_fell    = ["Stay down.", "That's that, then.", "Hah. Not so tough now."]
status_self = ["Ugh, me guts. What is that?", "Something's crawling in me blood.", "Worse than a bad prawn, this."]
status_warn = ["You look rotten. Sort it out.", "Oi, that's eating you. Fix it.", "Back off and deal with that."]
answer      = ["Yeah, yeah.", "I heard you.", "What? I'm busy."]

[yura]
companion.skills = "A katana with an uncommonly long blade. Keeps his distance, waits for the opening, and strikes once where others would strike three times."
companion.beside = "Courteous even in a fight: warns of a blow before it comes, owns his own mistakes, and gives credit where it is due."
engaged     = ["Keep your guard up. It begins.", "My blade is drawn. So be it.", "Enough words. Come."]
struck_hard = ["Well struck. Too well.", "Hm! I was slow.", "A heavy hand, that."]
low_hp      = ["I am not finished. Not yet.", "Breathe. The blade is still true.", "So much blood. I have seen more."]
ally_fell   = ["A brave end. It won't be wasted.", "Fallen. Forgive me, I was slow.", "Grieve after. Guard up."]
foe_fell    = ["It is done. Well fought.", "Let that be the end of it.", "Rest. The fight is over."]
status_self = ["Something foul is in the wound.", "My grip weakens. Steady, now.", "An ill thing. I must be brief."]
status_warn = ["You are afflicted. See to it.", "Step back. Tend to yourself.", "Careful. That can be your death."]
answer      = ["I hear you.", "As you say.", "Indeed. Understood."]

[edgar]
companion.skills = "A long halberd, swung wide, with a soldier's drill in every stroke. Holds his ground and keeps the foe at the length of it."
companion.beside = "Fights as he stands watch: gives short orders, wastes no movement, and never leaves whoever is beside him."
engaged     = ["Halt. You'll go no further.", "Stand fast. Here it comes.", "To arms. Hold the line."]
struck_hard = ["Hm. A sound blow.", "I stand. I still stand.", "Heavy. Keep your footing."]
low_hp      = ["Wounded. Not relieved.", "I can hold. That's my duty.", "Duty first. Blood after."]
ally_fell   = ["One lost. Close ranks.", "Fallen at the post. An honest end.", "We mourn after. Hold."]
foe_fell    = ["It's down. Stay watchful.", "Settled. Back to the watch.", "That's the end of it."]
status_self = ["I'm afflicted. I can still stand.", "Some sickness. See it through.", "My limbs are heavy. No matter."]
status_warn = ["You're afflicted. Fall back and mend.", "See to yourself. Quickly, now.", "That will kill you. Tend to it."]
answer      = ["Understood.", "Heard.", "Very good."]

[jerren]
companion.skills = "A great wave-edged sword, set alight when he wants it so, and a little sorcery besides: a conjured blade that hangs in the air and strikes late."
companion.beside = "Enjoys a good fight and says so. Laughs at a near miss, cheers a strong blow from anyone, and has no use for those who hang back."
engaged     = ["Hah! Now we're talking.", "A proper fight at last!", "Come on, then! Show me something."]
struck_hard = ["Hah! That's more like it!", "Oof. There's an arm behind that.", "Felt that one in my teeth."]
low_hp      = ["These old bones aren't done yet.", "Hah... still standing, aren't I?", "Bleeding like a pig. Go on!"]
ally_fell   = ["Down fighting. Can't ask for better.", "Blast. A good sword gone.", "Fell on the field. An honest end."]
foe_fell    = ["Hah! Down it goes!", "Good fight. Short, but good.", "That's how it's done!"]
status_self = ["Bah, some filth in the blood.", "My arm's gone numb. Other one works.", "Feeling foul. Never mind it!"]
status_warn = ["You're green as grass. Fix that!", "Shake it off, or it'll floor you.", "Get clear and patch yourself up!"]
answer      = ["Hah! Loud and clear.", "Right you are!", "Aye, aye."]

[bernahl]
companion.skills = "Heavy arms swung in both hands with a lifetime's practice, and the arts of battle he teaches. Steels himself with a prayer before the first blow."
companion.beside = "Wastes no breath: names a mistake once, gives credit in a word or two, and fights as if it were one more day's work."
engaged     = ["Right. To work.", "Feet apart. Here we go.", "No more talk. Fight."]
struck_hard = ["Hm. Clean hit.", "Sloppy of me.", "Hard arm. Fair enough."]
low_hp      = ["I've walked off worse.", "Not like this.", "Still breathing. Still swinging."]
ally_fell   = ["Gone. That's war for you.", "One less. Keep your feet.", "No time to weep. Fight."]
foe_fell    = ["Done. Next.", "That's finished.", "Fought hard. Died anyway."]
status_self = ["Bad blood in me. Keep going.", "Hm. That's not right.", "Arms like lead. Swing anyway."]
status_warn = ["You're sick. Deal with it.", "Don't fight with that in you.", "Back off and cure it."]
answer      = ["Hm. Heard.", "Right.", "Got it."]

[dung_eater]
companion.skills = "A long jagged greatsword that looks torn out of some huge body. Slow, heavy strokes, with nothing held back."
companion.beside = "Fights beside another without regard for them. Says little, thanks nobody, and finds friend and foe alike beneath him."
engaged     = ["Come and be nothing.", "Another one. Very well.", "Not worth the blade."]
struck_hard = ["It changes nothing.", "Is that all there is?", "I felt it. No more."]
low_hp      = ["I do not end here.", "Blood. Only blood.", "This flesh is nothing."]
ally_fell   = ["Weak.", "Leave it where it lies.", "Nothing is lost."]
foe_fell    = ["Now lie there.", "Worthless.", "So it ends. As it should."]
status_self = ["Filth in the blood. Let it stay.", "This? This is little.", "Rot or venom. All one to me."]
status_warn = ["It has you already.", "You sicken. See to it, or don't.", "It eats at you."]
answer      = ["Be silent.", "I heard.", "Speak less."]

[shabriri]
companion.skills = "A swordsman's body and the flame of frenzy: a katana in one hand, a yellow fire that pours from the eyes, and a scream that maddens whoever hears it."
companion.beside = "Courteous and delighted: praises the fight as if it were a sermon, and sees the flame in every blow given or taken."
engaged     = ["Ah! Let us begin, gladly.", "Come. The flame is patient.", "Now, burn a little."]
struck_hard = ["Ah! How it blazes.", "Wonderful. Such fervour.", "This body complains. I do not."]
low_hp      = ["The flame has not gone out.", "Flesh fails. The flame does not.", "Almost ash. Almost!"]
ally_fell   = ["Do not weep. All return to one.", "Gone to the flame ahead of us.", "One light fewer. The fire remains."]
foe_fell    = ["There. No more suffering.", "At rest. How I envy it.", "See how easily it ends."]
status_self = ["Some lesser fire is in me.", "This flesh sickens. Let it.", "Ah. A small thing."]
status_warn = ["You are ailing, dear friend.", "Tend to yourself. The flame can wait.", "Something gnaws at you. Burn it away."]
answer      = ["I hear you. Always.", "Yes, yes. Gladly.", "Ah. As you wish."]

[melina]
companion.skills = "A short blade and the golden prayers of the Erdtree. She closes in for one quick stroke, draws off, and can mend the wounds of whoever stands near."
companion.beside = "Quiet beside another. Says only what needs saying, watches for wounds more than for openings, and lets a victory pass without remark."
engaged     = ["I'm ready.", "There's no avoiding this.", "Quietly, now. And quickly."]
struck_hard = ["I'm hurt. It can wait.", "That was heavy.", "I should have seen that coming."]
low_hp      = ["I can't take much more of this.", "Not yet. There's more to do.", "A little further. That's all."]
ally_fell   = ["Gone. I'm sorry.", "Someone has fallen. Stay close.", "There was nothing to be done."]
foe_fell    = ["It's over.", "It won't get up.", "Be still now."]
status_self = ["Something's wrong. I can feel it.", "This is slowing me.", "I'm unwell. I can manage."]
status_warn = ["You're not well. See to it.", "That's spreading. Don't leave it.", "Stop a moment. Tend to yourself."]
answer      = ["Yes.", "I hear you.", "Very well."]
```

## In the files

On the Engine's word (K734) the lines stand in the seven files on `feat/lore`, with the cases of
`test_pool_persona.cpp` that count who fights. A case says who answers a call: all who fight but Varré.

Stages at which one of the new four cannot fight, or cannot be called, are marked `fights = false`, so that no line is
prepared for them: Nepheli at the Hold (three stages), Rogier at the Hold (six) and Sellen in chains, as a stone and
ruined (three). D has none: he is called both before and after he first sits at the Hold. Of the second part, Millicent
sick in the church and after her sisters, Boggart and Yura dying, the Dung Eater before his body is let out, and Melina
everywhere but in the capital, once she has parted from the Tarnished.

**A fault found on the way (FACT).** The batch prompt took the stage by its place among the stages with fight lines, not
among all of them, so a persona with a barred stage was given an earlier stage's road: Alexander at the festival was
told that the general is dead. It had been in the game since those marks came (K278). Mended in 99af09d2, a commit of
its own (K741), with a case that failed at 22 stages of eight people without it.

## Settled by the Engine (K738)

- The rows of those who come when called are bound to their personas as a form of their own, `summon`, in
  `identity/personas.toml`: such a body fights and speaks its fight lines, and holds no talk.
- A prepared batch holds the road of the stage, also for one called before they are met. No line may speak of an earlier
  meeting, a place or a name, so it stays. Lore read the roads of the eight at every stage at which they fight: none
  gives away what a stranger should not hear.
- At two of Sellen's stages, `stone_given` and `ruined`, `chat = "mute"` keeps her silent in a fight too, and she has
  no line prepared there.

**Later (2026-12-24, K749): none of these lines can be shown yet.** It still has to be made sure that they never speak
over the game's own voice, and EldenNet isn't told yet of a fight between two who are not the Tarnished. The Engine asks
Lodestar and Quarry for what those checks need. The lines wait, tested off game by V31, and no more are written before.
