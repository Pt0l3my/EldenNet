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
