# Proposal 0023: every memory kept, and the right ones recalled

*2026-12-27 · Asked for by the owner (O283); the search model is a question of its own (O284). It changes O202's "later,
optional" for embeddings, for memories only, and takes the place of MEM §4.5's `SceneRecall`. For the package after
prealpha.20.*

## 1. What the owner asked for

"how does memory recall work? how are the memories reference for recalls? how many can be recalled (is there a limit, a
setting)?" Then, to the offer to build it with a setting: "Build memory recall". Then: "yes we need a robust referencing
system when embedding memories so we can allow a large sum of memories per NPC and not to worry that only the right ones
get recalled every dialogue into the prompt. / I reckon we should also add importance scoring, subjects, and smart
memory embedding system from SkyrimNet." (2026-12-27)

Read sentence by sentence, that is: many memories for each character; references on each; a search by meaning; only the
fitting ones in a prompt; importance as a score; subjects; and a setting for how many.

## 2. What there is today

- A journal holds the story so far and at most 8 memories of the Tarnished and 6 of other people. The lightest goes when
  a new one comes. Up to 7 stand in every prompt, the heaviest first, whatever is being talked of. No setting.
- What went still stands in the journal's older versions in the player's file, but nothing reads it. One that is lighter
  than all 8 as it is written is never stored at all.
- Each memory has references already, set by code: the lines and events it comes from, who was in them, the place, the
  encyclopedia's subjects of those lines, when. The model gives its weight in one of three words, a feeling and two tags
  from a list of ten.

## 3. What SkyrimNet does

One memory for each witness of a scene, in the first person, written so that it can be found again; importance from 0 to
1 by a rubric; five to ten tags; an embedding of each, by a small model inside the mod, on the processor; thousands for
each character. For a reply: a search with the player's line and one with the talk, a score of likeness, people, words,
place, time and feeling, and five memories in the prompt as a rule, one to ten by a setting. An edited memory is
embedded anew. We follow that structure; prompts, code and numbers are our own (O53, O84).

## 4. What we measured (WHY§2094)

One invented trader's 110 memories with subjects and importance, and 400 more of the same trader on other matters. 150
lines a player might type (60 of ours; 90 written by a second hand that never saw ours), each with the memories it ought
to bring back. The share of lines with a right memory among the first five:

| Way | 110 memories | 310 | 510 | 510, among the first eight |
|---|---|---|---|---|
| Shared words alone | 65, 67 % | 63, 59 % | 53, 51 % | 60, 59 % |
| all-MiniLM-L6-v2 (Apache-2.0, 23 MB) | 92, 93 % | 83, 87 % | 82, 79 % | 83, 86 % |
| Bekko a8m (MIT, about 110 MB) | 90, 93 % | 80, 88 % | 78, 86 % | 80, 90 % |
| BGE-small-en-v1.5 (MIT, about 34 MB) | 87, 96 % | 82, 91 % | 82, 88 % | 83, 92 % |
| Bekko a25m (MIT, 137 MB to fetch) | 90, 94 % | 87, 94 % | 82, 92 % | 85, 92 % |

(Our own lines first, then the second hand's.)

- **BGE-small** holds up best among the small ones as the memories grow, on the lines we did not write, and English is
  all that prompts and memories are in (O16). It ships. **Bekko a25m**, SkyrimNet's choice of today, is a little better
  with hundreds of memories, several times the size, and knows other languages too: a choice, fetched when it is picked
  (O284, decided the same day).
- Meaning finds what words miss: "my mount is well" and a horse called by its name.
- The subjects help: a memory is embedded with its subjects behind it. Words added to the score, or importance, change
  little either way; a second model that reads each line and memory together costs twenty times as much for one point.
- With hundreds of memories no search is certain. So the references and the talk itself have to narrow it (§5.4), and
  eight in a prompt are better than five.
- About a third of lines that call for no memory bring a weak one. That does no harm in a prompt that says these are
  memories, but it is why the heaviest keep places of their own.

These are the bounds of a test set of our own, not of play. R6 measures it again on the finished code.

## 5. The plan

### 5.1 The store

Every memory is a row of its own from the moment it is written: text, basis, importance, feeling, subjects, and its
references (the lines and events, people, place, subjects of the encyclopedia, when it was made and changed). The
journal keeps its short list for the memory job to work on; what leaves that list stays in the store. At most 5,000 for
a character and journey; past that the lightest and oldest go, never one marked "never forgotten". What an existing
playthrough's older versions still hold is taken in at the first start. Rolling back, Forget, a new journey and the
page's Edit and Delete (O282) hold for a row as they do for the journal.

*2026-12-27, before the store is built (y1.204, Quarry's reading; QY278):*

- **One row a wording.** A row says whose memory it is, its number (`k12`), the journal version that wrote it, whether it
  is held or over, and the memory itself as the journal writes it. A changed memory gets a further row; the newest one
  counts. A rollback takes the rows of each journal version it takes, so a memory gets the words back that it had then.
- **Written with the journal, in its transaction.** The store itself compares the new version's list with the newest
  rows and writes what is new or changed. The core adds what never came on the list: a new memory lighter than all that
  are kept, and what the memory model let go.
- **Over is not left.** A memory that leaves the short list for want of room stays and is searched. One that the memory
  model says no longer holds is over: its row says so, it is never recalled, and a rollback to before that brings it
  back. In the versions written before this, a memory that left while its group had room to spare counts as let go and
  isn't taken in; one that left a full list is.
- **A number names one memory.** It was given again once its memory had left the list, which test/memory-numbers mends.
  Where two memories of the old versions had the same number, the time of their first writing tells them apart: the
  newer one is taken in under it.
  *Later (2026-12-27, as built):* both are taken in, each with its own time. The older stays hidden behind the newer, and
  comes forward only when a rollback takes the newer away; a new number is always past every one ever given.
- **Edit and Delete go through every row** of that memory, as they go through every version of the journal, and take the
  vectors made of its words along.
- **No index of words.** The one reserved in the first tables was never filled, and it would keep a deleted word in the
  file. It goes. Words are compared in memory, over the rows at hand.
- **Vectors** belong to a row, one byte a number (384 bytes), with the name of the model that made them. The store's own
  thread makes them while it has nothing else to do, a few at a time. A memory without one yet is found by its words.

### 5.2 What the memory job writes

- **To be found again:** each new memory names people, places and things instead of "it" and "there".
- **Subjects:** two to five short phrases of its own words, beside the ten tags.
- **Importance** by a rubric in words, as models pick words better than numbers: passing, kept, weighty, never
  forgotten. Code turns the word into a number and moves it by what it knows: a blow, a death, a promise proved.
- Up to five new ones a talk, not three. The job is also shown the older memories the talk touches, so that it changes
  one instead of writing its twin.
- **A word for "over":** it names the memories that no longer hold, a promise kept or a danger past. What it names
  neither as kept nor as over only leaves the short list.

### 5.3 The search by meaning

A small model turns a text into 384 numbers, so that texts of like meaning lie close together. It runs on the player's
own processor inside EldenNet, on a thread of low priority, by our own code: no server, nothing to set up, nothing sent
anywhere. BGE-small comes with EldenNet. A setting beside the number picks the bigger Bekko in its place: the page says
its size and where it comes from, fetches it once at the player's press, checks its sum, and serves on with BGE-small
until it is ready. Picking it is that press; a start never fetches. Its row there has **Stop** on the way, **Fetch**
where that came to nothing, and **Remove** while it is not in use. The vectors stand in the playthrough's file beside
their memory, with a mark of the text they were made from, and are made anew when the text or the model changes. Without
the model's file, recall works by words and references alone.

*Later (2026-12-27, as built, WHY§2096):* two numbers stand in the head of a model's file, as each net has a scale of its
own: from what likeness on a memory may be what a line is about, and from what on two memories may be one thing told
twice.

### 5.4 Which ones a reply gets

For each reply, in this order:
1. **Always:** the protected one and the two heaviest, for what nobody would forget.
2. **What this brings back:** the best by meaning (the line itself, and the line with the talk before it), raised when a
   memory's people are here or named, when it shares a subject of the encyclopedia with the line, when it happened in
   this place, by shared rare words, and a little by importance. Two that say the same count once. What the last turns
   brought back stays near, so that a talk doesn't lose its thread.
3. **Free places** go to the heaviest and newest, as today.

They stand under "You remember of this:" (Lore's wording: it is what anybody would say aloud), the best one last. The
block's bound grows with the number set. The same choice serves lines spoken unasked, with the place, the people and
the event in place of the player's line.

*Later (2026-12-27, as built, WHY§2096):* "Two that say the same count once" holds for the very same words alone. A net
puts "I owe them" and "They owe me" as near to each other as two tellings of one thing, so what is only near waits behind
the rest and comes where there is room. Three are always there for their weight; each one brought back raises the block's
bound by 40 tokens.

### 5.5 What the player sees

- **Settings:** "Memories in a reply", 3 to 16, 8 at first, beside "They remember you".
- **History › Memories:** all of a character's memories, with a search, their subjects and importance; Edit and Delete
  as now, importance and subjects to edit too.
- The log says how many there are, how many were shown and by which of the three ways, and how long it took: never a
  word of them.

*Later (2026-12-27, as built):* the page lists the newest 400 and says how many there are; its search reads the words and
the subjects; "Matters" sets the importance in the memory job's four words, as Passing, Ordinary, Weighty and Never
forgotten. The subjects are read where a memory opens, and are not edited by hand.

### 5.6 Knowledge stays as it is

The encyclopedia's entries come with their references and are picked by keys and rules (O202). Only memories, which
nobody can prepare, are searched by meaning.

## 6. The parts

| Part | What | Check |
|---|---|---|
| R1 | The model's code: words to pieces, the network, the vector | the same vectors as the published model; time on one core |
| R2 | The store's rows, taking in the old ones, rollback, Forget, Edit | store tests, an old file of each version |
| R3 | The memory job: subjects, importance, up to five, the older ones shown | the memory sets, before and after |
| R4 | The choice in the core, the block, the setting | core tests, goldens, whole talks |
| R5 | The page and its search | page tests, the stand-in game |
| R6 | The test set in the repository, the measure again; a Jobrunner pack that asks for old matters | right memory, right answer |
| R7 | The bigger model as a choice: its network and its way to cut words, the fetch, the page | same vectors as published (WHY§2099); a cut-off fetch |

## 7. Bounds

- No memory leaves the PC but in a prompt to the player's own provider, as today, and the pages on privacy say how many
  a reply carries.
- A vector is made from a memory's words: it goes when the memory goes. After a Delete, neither the word nor the vector
  is left anywhere in the file; the test that looks for a deleted word looks in the rows too.
- The model's file is data with a pinned sum, credited in THIRD_PARTY and the notices; it is fetched for the build and
  never committed.
