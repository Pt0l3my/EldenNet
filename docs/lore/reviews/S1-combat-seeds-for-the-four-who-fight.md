# S1: combat seeds for the four who fight

2026-12-20. A draft, before its second reading. The Engine session asked (K275) for the combat seed lines of the
four shipped characters who fight: Blaidd, Alexander, Patches and Varré. Eight keys each, three lines a key, ninety-
six in all: `engaged`, `struck_hard`, `low_hp`, `ally_fell`, `foe_fell`, `status_self`, `status_warn` and `answer`
(NPC §9.11). A seed is shown as it stands, never prompted, and serves every meeting and every stage in which the
character fights, as a friend at the Tarnished's side or as a foe.

## The rules each line keeps (NPC §4.4, §9.5, K275)

- One breath: at most ten words and two sentences.
- Fits either opponent: the word Tarnished is in none, and no line says whose side the speaker is on.
- No gendered word, no proper noun, no time, weather or place, no greeting, no promise.
- Nothing that implies an earlier meeting.
- Fits any ailment (`status_self`, `status_warn`) and any shout (`answer`).
- The character's own voice, from the voice fields of its file: the wolf-headed warrior's few plain words, the
  jar's booming cheer, the merchant's patter and whine, the white-masked man's courteous barbs.
- Our own words: written from those fields, not from anything the characters say in the game.

Checked by script against these rules and the lexicon's hard, promise and context lists: none found. The soft
list's interjections open sixteen of the ninety-six, the characters' own openers.

## The lines

```toml
[blaidd]
engaged = [
  "Hm. So it's a fight.",
  "Stand fast. This one's mine.",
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
  "So. It's finished.",
]
status_self = [
  "Something foul's in my blood.",
  "Hm. It's got into me.",
  "I'm tainted. Keep moving.",
]
status_warn = [
  "You're stricken. Fall back.",
  "It's in you. Get clear.",
  "Careful. That sickness spreads through you.",
]
answer = [
  "Aye.",
  "I hear you.",
  "With you. Go.",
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
  "Good! Strike harder still!",
]
low_hp = [
  "I am cracked, yet I stand!",
  "Not broken yet. Not yet!",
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
  "Victory! What a fight that was!",
]
status_self = [
  "Some foulness works in my innards!",
  "Ah, a wicked ailment! No matter!",
  "It gnaws within, yet the vessel holds!",
]
status_warn = [
  "You are afflicted! Take care!",
  "That ailment has you! Stand back a while!",
  "Mind yourself! Some foulness clings to you!",
]
answer = [
  "Ha! Well said!",
  "Aye, I hear you!",
  "Right beside you! Onward!",
]

[patches]
engaged = [
  "Oh, now you've done it, friend.",
  "Well, no hard feelings, eh? Just business.",
  "Easy now! Let's get this over with.",
]
struck_hard = [
  "Steady on, that really hurt!",
  "Have a heart, friend! No call for that!",
  "You brute! Mind the shield!",
]
low_hp = [
  "Wait, wait! Can't we talk about this?",
  "Oh, I'm done for. Truly done for!",
  "Enough! I've had my fill of this!",
]
ally_fell = [
  "Oh, that's bad. That's very bad.",
  "Well, they're gone. Time to think of myself.",
  "Down already? I'm not paid for this!",
]
foe_fell = [
  "Ha! Never doubted it for a moment.",
  "Well, well. Anything worth taking on that one?",
  "There! Easy as picking pockets.",
]
status_self = [
  "I feel dreadful. Something's got into me!",
  "What is this muck? Get it off!",
  "I'm sick as a dog! Somebody do something!",
]
status_warn = [
  "Friend, you look terrible. See to that!",
  "Careful! That nasty stuff's all over you.",
  "You've caught something. Keep it off me!",
]
answer = [
  "Right you are, friend!",
  "I'm coming, I'm coming!",
  "Yes, yes, I heard!",
]

[varre]
engaged = [
  "So it begins, does it?",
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
  "Well done. Neatly ended, I'd say.",
]
status_self = [
  "Something unpleasant is in my veins.",
  "How vexing. I do feel rather unwell.",
  "A taint? How very crude.",
]
status_warn = [
  "You look unwell. Do see to it.",
  "Ah, that affliction suits you poorly. Step away.",
  "Careful. You are carrying something foul.",
]
answer = [
  "Quite so.",
  "Ah, I hear you. Patience.",
  "Indeed. After you.",
]
```

## Notes

- **Stages.** Seeds are the character's, not a stage's. Two stages may want none of them: Blaidd at `mad`, whose
  mind is gone, and Varré at `maze_beaten`, who is dying. Whether a stage can bar its character's seeds is the
  Engine session's to say.
- **Alexander** speaks of cracks, a brim and a vessel: he is plainly a jar to anyone who meets him.
- **Varré** speaks of his own blood once, as anyone wounded might; nothing tells whom he serves.
- **`ally_fell`** and **`answer`** suppose a comrade, and fire only where there is one.
