# S1: combat seeds for the four who fight

2026-12-20. Read by the second reader (batch 39) and mended: the lines below are final. The Engine session asked
(K275) for the combat seed lines of the four shipped characters who fight: Blaidd, Alexander, Patches and Varré.
Eight keys each, three lines a key, ninety-six in all: `engaged`, `struck_hard`, `low_hp`, `ally_fell`, `foe_fell`,
`status_self`, `status_warn` and `answer` (NPC §9.11). A seed is shown as it stands, never prompted, and serves
every meeting and every stage in which the character fights, as a friend at the Tarnished's side or as a foe.

## The rules each line keeps (NPC §4.4, §9.5, K275)

- One breath: at most ten words and two sentences.
- Fits either opponent: the word Tarnished is in none, and no line says whose side the speaker is on.
- No gendered word, no proper noun, no time, weather or place, no greeting, no promise.
- Nothing that implies an earlier meeting.
- Fits any ailment (`status_self`, `status_warn`) and any shout (`answer`).
- The character's own voice, from the voice fields of its file: the wolf-headed warrior's few plain words, the
  jar's booming cheer, the merchant's patter and whine, the white-masked man's courteous barbs.
- Our own words: written from those fields, not from anything the characters say in the game.

Checked by script against these rules and the lexicon's hard, promise and context lists: none found. The soft list's
interjections open 17 of the ninety-six, the characters' own openers.

## The lines

```toml
[blaidd]
engaged = [
  "Hm. So it's a fight.",
  "Blades out, then.",
  "Come, then. Show me your teeth.",
]
struck_hard = [
  "Hm. A good blow.",
  "That one bit deep.",
  "I've had worse. Keep coming.",
]
low_hp = [
  "Still standing. Still hunting.",
  "Not yet. I'm not done yet.",
  "Bleeding. No matter.",
]
ally_fell = [
  "One of ours is down.",
  "Fallen. Make it count.",
  "Down. Someone answers for that.",
]
foe_fell = [
  "Done. Clean enough.",
  "That's one less.",
  "Stay down.",
]
status_self = [
  "Something's taken hold of me.",
  "Hm. It's got into me.",
  "Tainted. Fight through it.",
]
status_warn = [
  "You're stricken. Fall back.",
  "It's in you. Get clear.",
  "That's taking hold of you. Tend it.",
]
answer = [
  "Aye.",
  "Heard.",
  "I'm with you.",
]

[alexander]
engaged = [
  "Ha! A worthy fight at last!",
  "Come on, then! Give me your best!",
  "Ah, splendid! Have at you!",
]
struck_hard = [
  "Ha, a mighty blow! Well struck!",
  "That rattled me to the brim!",
  "Ho! What an arm you have!",
]
low_hp = [
  "I am cracked, yet I stand!",
  "Hold fast, old clay! Hold!",
  "A warrior does not yield to cracks!",
]
ally_fell = [
  "A brave one has fallen! Fight on!",
  "Ah, a warrior's end. Honour it with blows!",
  "Fallen! Then I fight for two!",
]
foe_fell = [
  "Ha! Splendidly fought, and splendidly ended!",
  "Down they go! A fine bout!",
  "Rest now. You fought well.",
]
status_self = [
  "Some foulness works in my innards!",
  "Ah, a wicked ailment! What of it?",
  "It gnaws within, yet the vessel holds!",
]
status_warn = [
  "You are afflicted! Take care!",
  "That ailment has you! Stand back a while!",
  "Mind yourself! Something ill clings to you!",
]
answer = [
  "Aye, I hear you!",
  "Ho! Understood!",
  "Right beside you!",
]

[patches]
engaged = [
  "Oh, now you've done it, friend.",
  "Well, somebody's got to come out on top.",
  "Easy now! Let's get this over with.",
]
struck_hard = [
  "Steady on, that really hurt!",
  "Ow! No call for that, friend!",
  "You brute! Mind the shield!",
]
low_hp = [
  "Ow, ow! This is going all wrong!",
  "Oh, I'm done for. Truly done for!",
  "Enough! I've had my fill of this!",
]
ally_fell = [
  "Oh, that's bad. That's very bad.",
  "Well, they're gone. Time to think of myself.",
  "Down? Then who's watching my back?",
]
foe_fell = [
  "Never doubted it for a moment.",
  "Well, well. Anything worth taking on that one?",
  "There! Easy as picking pockets.",
]
status_self = [
  "I feel dreadful. Something's wrong with me!",
  "Ugh, what's it doing to me?",
  "I'm in a bad way! Somebody do something!",
]
status_warn = [
  "Friend, you're in a state. Mend it, quick!",
  "That's got hold of you. I'd be worried.",
  "Whatever that is, keep it off me!",
]
answer = [
  "Right you are, friend!",
  "All right, all right!",
  "Yes, yes, I heard!",
]

[varre]
engaged = [
  "Oh, must we? Very well.",
  "Do forgive me. This must be done.",
  "Well. How very bold of you.",
]
struck_hard = [
  "How uncouth.",
  "Nicely struck. I am almost impressed.",
  "Careful, now. These robes stain so easily.",
]
low_hp = [
  "My own blood. How novel.",
  "Not like this. Surely not like this?",
  "Well. It seems I have misjudged you.",
]
ally_fell = [
  "A pity. So little promise in that one.",
  "Ah, fallen already? How disappointing.",
  "One fewer. Do try to keep up.",
]
foe_fell = [
  "There. Was that so very hard?",
  "Such a mess you've left.",
  "Neatly ended, I'd say.",
]
status_self = [
  "Something unpleasant is in my veins.",
  "How vexing. I do feel rather unwell.",
  "A taint? How very crude.",
]
status_warn = [
  "You look unwell. Do see to it.",
  "Ah, that affliction suits you poorly. Step away.",
  "You carry something that does not become you.",
]
answer = [
  "Quite so.",
  "Noted. Patience.",
  "Indeed. After you.",
]
```

## Notes

- **Stages.** These are each character's own seeds, used wherever a stage carries none of its own (a stage may:
  `[stages.seed]`). They suppose a character in its right mind and able to fight. Blaidd at `mad` fights, but these
  level lines would be false in that mouth: the stage wants either no combat seeds or a set of its own, which Lore
  writes if the Engine session says the stage takes one. Some stages hold no fight at all, such as Blaidd at
  `imprisoned`, Alexander at `stuck` and `stuck_again`, Patches at `wounded` and Varré at `maze_beaten`. Whether the
  combat keys can fire there is the Engine session's to say.
- **Alexander** speaks of cracks, a brim, clay and a vessel: he is plainly a jar to anyone who meets him.
- **Varré** speaks of his own blood once, as anyone wounded might, and of veins and stained robes; nothing tells
  whom he serves.
- **`ally_fell`**, **`status_warn`** and **`answer`** suppose a comrade, and fire only where there is one. The other
  five keys hold no line spoken to a comrade.

## The second reading (batch 39)

The counted rules were kept. From reading, the second reader named about two dozen lines; each finding was checked
against NPC §4.4 and the character's file, and all were taken. 31 of the ninety-six lines changed.

- **Told the side, or spoke to a comrade outside the comrade keys** (three lines): Blaidd's second `engaged` line
  and third `status_self` line, and Varré's third `foe_fell` line.
- **An offer** (rule 8): Patches' first `low_hp` line asked for a parley.
- **Too near what the characters may say in the game** (three lines, from the reader's memory, which nothing here
  can check): two of Patches' and one of Alexander's. Changed without checking: a line of ours loses nothing by
  standing further off.
- **Fitted only some ailments** (four lines): a substance on the skin or a sickness does not fit bleeding, frost or
  madness. The `status` lines now name no kind of ailment.
- **Fitted only some shouts** (`answer`): a cheer does not answer a cry of pain, and "coming" does not answer "fall
  back". Every `answer` line is now a plain word of having heard.
- **Alike across the four**: eight phrases or openers stood in two or more characters' sets. One character keeps
  each; the others changed.
- **Voice and variety**: two modern-sounding lines of Patches', an opener borrowed from another character in two
  places, and two `foe_fell` sets of one shape each (rule 9).
- **The notes**: the first was untrue as put, since a stage may carry seeds of its own, and its list was short; the
  fourth left out `status_warn`. Both are rewritten above.

Spoilers: none found. The mended lines were checked by script again and not read a second time.

## Blaidd at `mad`: a set of the stage's own (added 2026-12-20)

The Engine session's answer to the first note (K278): a stage's seed may carry the eight combat keys, all or none,
and a stage without them takes the character's; a stage can also bar the keys, and the stages named in that note are
barred. For `mad` it asked for a set of the stage's own. He stands at the door of his lady's tower, speaking to
himself, and has turned on the Tarnished; talk is refused there. The lines show what the player is shown at that
step and nothing of why his mind has gone. He has no one of his own side there, so the three comrade keys are
written to stand as a mad one's mutter if they ever fire.

```toml
[stage.mad]
engaged = [
  "No further. Not one step.",
  "Away from this door! Away!",
  "None come near. None.",
]
struck_hard = [
  "Rrgh. Is that all?",
  "Cut me, then. I stay.",
  "Pain. Only pain.",
]
low_hp = [
  "Legs, hold. Hold!",
  "I can't fall. Not here.",
  "Finish it, then! If you can!",
]
ally_fell = [
  "Gone. All of them gone.",
  "Fewer and fewer. So be it.",
  "Alone, then. Alone is enough.",
]
foe_fell = [
  "Quiet. Quiet at last.",
  "It's kept. The door is kept.",
  "Over. Now leave me be.",
]
status_self = [
  "Whatever this is, I stay.",
  "Do your worst. All one to me.",
  "It bites. Let it bite.",
]
status_warn = [
  "Tend yourself. Leave me to this.",
  "You're marked. Get away from me.",
  "Hurt, are you? Then go.",
]
answer = [
  "Who speaks?",
  "Hush. Let me listen.",
  "Not now. Not now.",
]
```

Checked by the same script, with the ninety-six beside it: the counted rules kept, no line the same as one above.
Read by the second reader (batch 40): fourteen of the first twenty-four stood. Ten lines changed: six stood too near
his own level-headed lines in the same key, so that the stage's set would not have sounded apart from them; four
more leaned on a line above, closed a third time on one refrain, or said he hears voices, which is a step past
speaking to himself and leans towards a cause. The door was named three times and is now named twice: a shout to
keep away and one word that it is kept, which is as much of a guard's purpose as his road carries. The mended lines
were checked by script again and not read a second time.
