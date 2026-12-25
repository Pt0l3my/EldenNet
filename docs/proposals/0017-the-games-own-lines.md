# Proposal 0017: The game's own lines, in the person's own words

**Status: draft of 2026-12-25 for O256's first step. The owner decided that it is built; §9 holds what still needs
their word. Nothing here is built.** A bare §n is a section of this proposal. The reader's side is worked out in
Quarry's page, proposal 0013 §20 on `docs/quarry`; this one is the engine's side: the prompt, what counts as told, and
the pages.

**Later (2026-12-25, O267).** The owner has said what the switch does: with it on, EldenNet takes over the talks started
with the game's own key. [0018](0018-the-games-talk-taken-over.md) has that, and its switches take the place of §2's. O264
is answered with yes. The passage, the prompt's rules of measure, the marks and §6 hold for both.

## 1. What the player gets

A person has something to say in the game: who they are, what they ask of the Tarnished, where to go next. Today that
comes with the game's talk key alone, line after line. With this on, the same person also tells it in the chat box, in
the course of the talk and in their own words, and doesn't start from the beginning again the next evening.

Nothing is written to the game in this step. The game's own talk still moves a quest on, and the page says so.

## 2. The two switches

Both stand on Voice › Text and subtitles, under a heading of their own.

| Switch | At first | What it says |
|---|---|---|
| Characters tell the game's own lines | off | "They tell what they have to say in the game in their own words, in its order. The game's own talk still moves a quest on. The words of those lines go to the AI model you use for dialogue." |
| Hide the game's own subtitles for these lines | on with the first | Shown only while the first is on. It comes with a later build, for it would be the first change to the running game (O256's Later). |

The second is not shown before it works. A switch that does nothing would only confuse.

## 3. The way of a line

1. The Tarnished stands before a person with a talk of the game's own. The reader knows the body and its talk.
2. The devkit's process follows that talk's script with the flags as they stand, as if the talk key were pressed, and
   gives the lines in order until the script waits for something (0013 §20.2, §20.3).
3. The reader in the game reads the text of each line by its number, from the game's own tables in memory. So a
   player's language and a mod's changed texts come out right.
4. The engine keeps them in memory alone, for as long as the talk is open, and leaves out those already told (§5).
5. The prompt gets the next passage (§4).

If any step doesn't know, there is no passage and the talk goes on as it does today. "Not known" is never a guess.

## 4. The prompt

The game cuts one thought into several lines, so a single line often means little. A **passage** is the next lines
together: at most four, at most 400 bytes, and never past a point where the script waits.

It stands in block 11, the task, right before what is asked, for one turn at a time:

> You have this to tell the Tarnished: "…" Tell it in your own words, true to what it says, and leave out nothing they
> would need: names, places, what is asked of them. If they asked something, answer that first. If it has no place in
> this talk yet, leave it for later.

- **When it fits** (O233: given the context and left to decide). When they greet, are silent or ask what one wants, the
  passage is what there is to say. That is how a talk moves on.
- **One passage a turn.** The next comes with the next reply, so the talk stays a talk.
- **Room in the prompt.** At most 210 tokens, the words that hand it over with it. Where the prompt is full, it gives up
  its least lines for them as it always does.
- **Room in the reply.** Its usual words, or the passage's own and ten more where that is more, up to 80; and two
  sentences for each line and one besides, up to seven, where any other reply is cut after three (WHY§1865).
- **No Recall ask that turn**, which would ask the model to doubt what the game itself has it say.
- **An unasked line carries none.** It is one page of subtitles, about twenty words, and a passage cut to that would
  count as told while half of it was missing. Somebody who has a quest for the Tarnished calls them over with a line of
  their own, as they do today (O32), and tells it in the talk.
- The rule against quoted sample lines (NPC §3.3) stays for all else: this is matter to be told, not a manner to copy.

## 5. What counts as told

| How | Sign |
|---|---|
| The game spoke it | Its script no longer leads there; or `talk_line` passes it while the talk is open |
| The person told it in the chat | What came on screen of the reply holds the passage's matter: every name in it, half of its other telling words or more, by their stems, and one at least of each line's. Else its first lines count as told, as many as it holds the matter of. A line with nothing to tell (a greeting, a sigh) counts with any reply |
| Given, and not taken up | After three turns with the same passage the telling rests until the next talk, or until the game's own talk moves on, so that nobody is pushed. What comes after isn't told before it |

The measure in the second row is a guess until it has been tried: §8 (3). It has to err on the side of "not told".
Telling a thing twice is a small fault, and never telling it is a large one.

*Later (2026-12-25, WHY§1876):* tried on 720 replies of the owner's two models. Half of the telling words is what a copy
holds, not a retelling: it is a third now, of the passage as a whole; and only a line with three or more telling words of
its own asks for one of them. Read by hand, the facts are kept in about 233 of 240 replies.

What was told is remembered with the journey, as a mark that can't be read back: a keyed hash of the line's number,
with a key that never leaves the player's PC (WHY§1571). It holds for one journey, and goes when the player has a
character forget.

## 6. What leaves the PC, and what is kept

- **To the model.** The passage is the game's own text. With a model in the cloud it leaves the PC. That is what "in
  their own words" needs, and the switch says it (§2).
- **In our files: nothing.** In requests.log, and so in the log download, the passage is replaced by "[a line of the
  game's own, left out]". Where it doesn't stand there as it was given, the whole message goes. A recorded session holds
  numbers alone. The page that shows a prompt as it was sent shows it whole, from memory, on the player's PC.
- **In memory jobs.** The person's reply is recorded, as every reply is. The passage isn't.
- **Spoilers.** It is what the game itself would say to this Tarnished at this moment, so no gate is needed (O86,
  O235). It tells nothing of what comes after the point where the script waits.

## 7. Where it doesn't apply

- Somebody without a talk of the game's own, or called to a fight: there is no passage.
- Lines that belong to a choice (to buy, to leave, to accept): the script waits there, so the passage ends before it.
  The person may say that something is to be settled "by the game's own talk" only in words of this world: "Come, let
  us do it properly."
- Voices from afar and a foe's words in a fight: not a talk.

## 8. The order of work

1. **The counts** on the owner's files (§9, 1): which call speaks, whether its lines run on, which questions stand on
   the way, which field holds the text's number. Quarry.
2. **The runner in the devkit's process**, and `lines`, the question to it. Quarry, from what stands on
   `test/next-lines`.
3. **The engine's side**, on an invented script in the stand-in game: the passage, block 11, the three signs, the
   marks, the gaps in the logs, the switch. Then a set for the owner's models: twenty invented passages, each in a
   talk of six turns. It counts how often a passage is told whole, how often the measure of §5 is right, and how often
   the reply repeats the line word for word. Engine.
   *Built on 2026-12-25 on wip/b28*: the passage, block 11, the second and third sign, the scene runner's `game_lines`
   step, the set (tests/told) and its count (told whole, in part, not at all, word for word), the marks in the store, and
   the gaps in the logs. Open: the switch, which shows once there is a reader.
4. **The silent trial** (0013 §20.4): an evening of play in which the engine only compares, and counts right, wrong
   and not known. It has to pass before a person tells a line.
5. **A package** with the switch.

Step 3 needs nothing of the owner's files, so it can be built while 1 and 2 wait.

## 9. For the owner

1. **Quarry's counts** need a new yes, for they look at the calls that speak. Kinds and counts alone leave the PC, no
   text and no line's number. Recommended: yes.
2. **The words of the game's lines go to the dialogue model**, on the player's own server or in the cloud.
   Recommended: yes, said beside the switch.

How the quest itself is moved on (O256's second step) and how the subtitles are held back come to them later, each
with what its trial has shown.
