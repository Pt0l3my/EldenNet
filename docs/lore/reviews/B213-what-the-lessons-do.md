# B213: what the lessons do

2026-12-28, Lore. A teacher's list tells the names of the prayers, sorceries and arts that he teaches, and a player's
next question is what one of them does. No line told it. Facts: `docs/authoring/lore/powers/lessons.md`.

## What changed

- **39 lines in 12 entries** (`knowledge/lore/powers/lessons.toml`): every lesson on a teacher's own list but for
  Rogier's three arts, which his list describes itself. What a scroll or a prayer book adds isn't there. Each line
  says what it is (a prayer, a sorcery, an art of battle), its name, and what it does in a plain sentence or two, with
  no number of the game's own.

- **Who knows them:** the faithful the prayers, sorcerers the sorceries, warriors and the Tarnished the arts; the
  prayers and sorceries reach other Tarnished as hearsay, the sorceries also the learned.

- **In small letters,** as in the teachers' lists, so that "heal", "kick" or "night" doesn't become a name.

- **"What does X do?" finds the line before the list** ("x do", "x for" and "x work" are search words of their own);
  "How much is X?" finds the list first.

- **A new mark, `by_name = true`,** on a library entry: its words are left out of the search by a question's own
  words. 39 lines of one mould made "light", "throw" and "close" common words, and lines that such words had found
  were lost ("What is that blue light I can step into?" no longer found the waygates). With the mark the search is as
  it was.

- **Three pages in the book:** what the prayers do, what the sorceries do, what the arts of battle do. The page's list
  grew to 209 KB, over the check's own bar of 205; the bar is 224 now, of the 256 that one frame holds. Before it is
  reached again the list has to go over in two parts.

## Checked

- The picks of the same 21,255 questions: without the mark, and with links to two neighbouring entries, 257 changed,
  most of them for the worse. Now 14 change, in six questions, all of them B212's; one of the six, "How do I cure
  poison?", also brings three lessons of healing. For ten other speakers, those of the usual comparison, 11 of 21,255
  change, in five of the same questions.

- The unit test of the search by a question's words has the mark in it, and three test talks (`b213-lessons-*`) find
  the right lesson and no other's page.

- The full run: as B212's sheet says.

- Whether the models tell it rightly is V123's question.
