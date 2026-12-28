# B212: a ware is found by its own name

2026-12-28, Lore. Found while V122 was read: "What do you want for the buckler?" brought nothing of the seller's list,
for a list is found by a dozen words of trade and no more fit. The Engine agreed (K1412.5), with one wish: such a word
counts only where the newest line names it.

## What changed

- **A new key, `wares`,** on a character's own lines (`knowledge/npcs/*.toml`): up to 24 words, each of at most 32
  characters. One of them finds the line as a search word does (score 4), once a turn however many are named, and only
  in the newest line: not in the lines before it, nor in the speaker's own last words. They don't stand in for the two
  topics that every line needs, and a word that is a topic already is refused.

- **21 lists of 12 people have them:** all who have a list of their own but Iji, whose stones are among his topics.
  Words that mean something else as often were left out after the count below: "sword", "knives", "kick" and "recipe"
  alone (now "any knives", "a kick", "any recipes").

- **A slip of the hand is mended for them too:** "telescpoe" finds the telescope.

## Checked

- The picks of 21,255 single questions, over every seller's own state: with the first words 25 questions changed, 17
  of them on the Night of the Black Knives or on somebody's sword. With the words as they are now nine turns change,
  in six questions: "Is this shield any good?", "What is this cookbook?" and three on healing and poison find the
  list, as they should, and one long question that says "shackles" finds it for Patches.

- No everyday word is newly read as a ware.

- A new unit test (B212) and three test talks (`b212-wares-*`): the list is there in the turn that names the ware, and
  gone in the next.

- The engine's full tests, run once for this and B213: 137 of 138, and the last after its own invented list was made
  longer for the new bar (B213). The 1,270 core tests pass, and 304 test states have no error.
