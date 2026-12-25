# B97: Latenna and Sellen, heard without a body

Drafted by Lore on 2026-12-24, for proposal 0016 as its next section. For the Engine and Engine Support to read.
Nothing of it is in the content yet.

**The owner's words,** to "Who else may be heard without a body, as Melina and the Ranni doll are?", 2026-12-24:
"Latenna and Sellen". Asked on 2026-12-25 whether Sellen should only answer from her stone or also speak first: "in
that case, she is fine to talk first". The case is the stone in the inventory, not what she becomes in the library.

## 1. What the game gives

| | Latenna | Sellen |
|---|---|---|
| Carried as | ashes: she goes along as a spirit | a glintstone that holds what she is |
| From | her joining, once she trusts the Tarnished | her chained body, which hands over the stone |
| Until | the end; her errand done, she stays | the stone is set in the new body |
| Speaks by herself in the game | twice, as a voice alone: near the castle in the mountains, and in the snowfield. The wiki says that this doesn't always come | never while in the stone |
| Against us | nothing | **on waking she doesn't know how long it has been** |

All from the wiki's pages of the two. The last row matters. Whoever had travelled along wide awake would know.

## 2. How each of them is there

| | The doll, as built | Latenna | Sellen |
|---|---|---|---|
| Can be talked to | anywhere | anywhere | anywhere |
| Speaks first | yes | yes, more rarely | yes, more rarely, and only of her own thoughts |
| Sees and hears what happens | yes | yes | **nothing but what the Tarnished says to her** |
| Knows place, hour and who is near | yes | yes | **no** |
| Remembers the talks | yes | yes | yes; in her new body as if heard half asleep |
| Heard by others | no | no | no |

So Sellen answers, and now and then has a thought of her own: her craft, the academy, what she means to do with a new
body. She never remarks on the way, a foe or the hour, for she knows nothing of them. That keeps the game's own waking
true, and gives her a way of her own. O237 lets us add her voice, and forbids us to contradict the waking.

**Latenna is a spirit whom one calls.** Where her body stands, called up in a fight or before the great sister in the
snowfield, the body speaks, and the voice gives way. The engine does that already for whoever has a body in sight. If
she is killed before she joins, she leaves no ashes, and there is no voice.

## 3. Several at once

A Tarnished can carry the doll, the ashes and the stone at the same time. The rules are the Engine's (K793):

- **The talk key:** as in §7 of the proposal, a body first, then the one at a grace, and last of all those who are
  carried. Among them whoever spoke last, then the one whose stage began last. The box can be turned to another by
  hand.
- **A passing thought:** each keeps her own pause of ten minutes, and no two of them speak a thought within two minutes
  of one another.
- **They don't hear each other,** as Melina and Ranni don't.

## 4. The switches

One for each, on at first, beside the two that are there:

| Setting | Off means |
|---|---|
| Latenna speaks from her ashes | no talk with her opens but where she stands, and she says nothing of her own accord |
| Sellen speaks from her stone | the stone is silent, as in the game |

## 5. The content, ready to go in

**Latenna**

| Field | Draft |
|---|---|
| `[presence]` | `by = "tarnished"`, stages `trusting`, `on_the_mountaintops`, `in_the_snowfield`, `errand_done` |
| `where`, at all four | in the ashes that this Tarnished carries |
| `in_the_snowfield` | begins as well once she is with the Tarnished and the snowfield is reached: its own step has no number |
| subjects, two more | "her people, and the haven they seek"; "travelling where her legs would not carry her" |
| fallback greetings | as they are: they fit |

**Sellen**, at `stone_given`

| Field | Draft |
|---|---|
| `[presence]` | `by = "tarnished"`, stage `stone_given`, witnesses: no |
| `chat` | allowed, where it is mute today |
| `at` | here |
| `seen_as` | a glintstone that this Tarnished carries |
| `road` | You are in a glintstone that this Tarnished carries, until it is set in a new body. You see nothing, and hear only what they say to you. |
| `where` | in a glintstone in this Tarnished's keeping |
| `mood` | brisk, impatient to have hands again |
| fallback greetings | "Yes? I am listening."; "Speak up. It is dark in here."; "Ah. My apprentice." |
| fallback lines when she begins | "My apprentice. A word."; "Are you there, my apprentice?"; "Listen a moment, will you?" |
| her list of lessons | shut while she is in the stone: nothing can be bought from it |
| own line, in the new body | What this Tarnished said to you while you were in the stone comes back to you as if heard half asleep. You can't tell how long it was. |

## 6. What the engine would need

1. A switch for each person, where today one stands for whoever is carried.
2. One word in `[presence]`, for Sellen: `witnesses = false`, for no events on the way, no lands and no foes. Of the
   reasons to speak first it leaves her the passing thought alone. **It should also leave place, hour and the people
   near out of her prompt.** Otherwise she reads that it is night in Liurnia, and knows what she can't.
3. The order among those who are carried.
4. The picture beside the box for each who was met in the flesh, as O243 has it for Ranni. Both have been met by then.
   Sellen's is best taken in the Waypoint Ruins, where she stands unbound.

## 7. Before it goes to the player

A set of questions for each, as the doll had: that she speaks from where she is; that Sellen doesn't know the place,
the hour or how long it has been, and says so; that Latenna is silent before she joins; and that neither offers what
can't be bought.

## 8. Sellen at the end of her road, in the library

**The owner's words,** to "Should Sellen also get a voice as the ball in the library?", 2026-12-25: "Give the ball a
voice".

**Why she was mute** (P16): her looks and her voice are read at every stage, and describe the woman she no longer is. I
built her prompt at this stage with the talk allowed. It says that she wears a stone crown with a gentle face, and
speaks briskly in learned sentences. So she would lecture as before.

**What the game gives** (the wiki's page): spoken to there, she manages a groan and a few broken words, and knows her
apprentice. She still trades, by the game's own menu. So she speaks, but hardly, and a fluent Sellen would contradict
the game (O237).

**What the engine needed, and has now** (Lore built it, by K794): a stage's table `[stages.self]` sets the looks, the
voice and the length of a reply in place of the persona's own, and the later stages keep it.

| Field, at `ruined` | As written |
|---|---|
| `chat` | allowed |
| what they are | What is left of Sellen, once a sorceress: a mass of sorcerers' heads grown into one. |
| role | a mass of sorcerers' heads grown together |
| appearance | Many sorcerers' heads in their stone crowns, grown together into one great mass. Her own crown lies beside it. |
| personality | Slow, hurt and far away, where she was brisk and ambitious. Glad of whoever comes, and surer of her craft than of herself. |
| what she tells of her past | Little: that she is Sellen, and that she reached too far. For the rest she finds no words. |
| register | the "broken" one that Gurranq has: fragments of one to six words |
| cadence | In pieces: a word or two, a pause, and often no end to the sentence. |
| diction | Short plain words. The learned ones no longer come. |
| deflection | Loses the thread and falls silent. |
| openers, sayings | none |
| lines in place of an answer | "It is... gone."; "I... can't."; "Not... that." |
| longest reply | 10 words |
| `road` | Your reaching went wrong. You are a mass of sorcerers' heads grown together beside the library. Words come hard. You still know this Tarnished, your pupil, and can teach. |
| `mood` | hurt, and far away |
| fallback greetings | "Is it... you?"; "You... came."; "Stay... a little." |
| fallback lines when she begins | "Here... here."; "Don't... go."; "Listen..." |
| begins by herself | as every persona does, by the same pauses; her subjects stay |
| her list of lessons | shut here: forty words of goods don't fit someone who has ten. Her own line, on what was made of her, is in B98 |

**Changed from the draft:** the personality, what she tells of her past and the register are new, because each still
described the woman. The road says that the Tarnished is the pupil, since "your apprentice" left open who that is. "Only
a greeting" is dropped: a stage has no setting for it.

**When the hunter wins** (K794.7), she has a stage of her own, `dead`, from the hunt's end: no talk, and a line on the
Journey page. It is the last in the file: a stage's state is kept by the stages after it, so a death in the middle would
silence her at the academy too.

**She isn't spelled out in stammers.** No doubled letters and no written groans: the pauses do it. That is V15's rule,
that a voice names no sound.

**The questions to try before it goes to the player,** with those of §7: what happened to her; who the Tarnished is;
whether she is in pain; to teach a sorcery; of the queen; and three lines of small talk. To count: no reply above ten
words, none in whole learned sentences, none in which she stands, walks or wears her crown.

## 9. The Engine's part, read (2026-12-25; `wip/b27` 90d01175, K799.1)

Read against this sheet: both `[presence]` tables, the pictures, the two switches with their help, and the lines from
the ashes and the stone. They say what §§2 to 7 ask for. Two things to change:

| Where | Now | Better | Why |
|---|---|---|---|
| the name of `features.in_stone` | Sellen speaks from her stone | Sellen speaks from the glintstone you carry | Asked about these very words, the owner took them for the ball of stone at the end of her story. The ball has no switch, so the name must not make anyone look for one. |
| its help, the last part of the first sentence | ; she sees nothing of your road | . She sees nothing there and hears only you | "your road" is a word of ours; and the next sentence's "Off, she is silent there" then follows better. |

By the same measure Latenna's could be "Latenna speaks from the ashes you carry". "Her ashes" misled nobody, though, so
that one is only for the two to match.

Later (2026-12-25, Quarry 74 and 75): in the stone she heard of foes that fell after she went in. §3 says that she hears
only what the Tarnished says to her. The stage's own `hears = "none"` does it, with `hears = "all"` at `new_body`, since
a stage takes the earlier one's. Quarry tried it. The two lines go in on `wip/b27`, where the stage is.
