# B106: questions about themselves

Written on 2026-12-25, by Lore. **State:** drafts for eight people and a rule for the engine; waits for V41, then for
the Engine session.

**What is missing.** The library holds the land, not the speaker, and a person's own file holds what has happened on
their road, not who they were before it. Asked "Where do you come from?" or "Do you have any family?", a model has
nothing to go by and may make it up.

**Why not simply write it into their notes.** Those stand in every prompt. The room there is nearly spent (80 words of
open notes at most), and what stands in a prompt always is told again and again (V30, B101).

**What is written.** `docs/lore/drafts/about-themselves.toml`: 18 notes for Roderika, Rogier, Nepheli, Alexander, Hewg,
Yura, Patches and Sellen, 39 to 69 words a person. The facts are on the saved wiki pages, the words are ours. Where the
game never tells a thing, the note says that they keep it to themselves, and nothing is made up.

**The rule asked for.** A new kind of note about the speaker, given only on a turn when

1. the line says `you` or `your`, and
2. either one of a list of plain words stands in it (home, family, sword, friend and so on, less some phrases that mean
   somebody else), or no topic was found in it at all.

Then all of a person's notes of this kind go in, under "You know". Both lists would be Lore's, in `aliases.toml`,
beside `here_words` and `here_not`.

**How the rule was found.** Counted with a script that matches words as the engine does, offline:

| What was tried | Lines on which it was measured | Found |
|---|---|---|
| phrases of each note's own | 40, written after the phrases | 12 |
| shared phrases for eight themes | 40 new ones | 12 |
| single words beside "you" | 40 new ones | 14 |
| the same, or no topic found at all (the rule) | 40 new ones | 30 |

Each row is measured on lines written after what it tests was settled. All ten that the rule misses find something in
the library instead ("Do you believe in the gods?"). Of the 475 different questions of our earlier sets the rule would
give the notes for 137, 37 by a word and 100 because nothing else was found. Many of those do ask about the person;
some do not ("What do you sell?"), and there the notes cost up to 69 words and no more.

**What it still misses.** A question that names something the library knows and has none of the words: "Were you at the
academy?", "Are you a ghost?". And a remark without "you": "That is a long sword."

**What I mended in my own drafts.** Four of them stood too near the game's wording and were written anew. "For longer
than you care to say" (Hewg) had no source and is out.

**For the second reader.** Is it right that Roderika knows what a red cloak means? The game says it of such cloaks, not
she. Rogier names D at the first meeting; in the game he does so once the Tarnished has met D.

**Read by the Engine session (K831, the same day).** The rule is agreed, with both lists in `aliases.toml`, and one
bound: these notes come last of what a turn is given, so that they never push out something the line named. Roderika
only suspects what the gift means. Rogier speaks of a friend and companion without the name until the Tarnished has met
D. Both wordings are in the drafts as `next`; V41's pack keeps the first ones, since it was out already.

**Next.** If V41 bears it out, the same for the other 35.

**Later the same day: where the second half of the rule is too loose.** "Nothing was found, and the line says you" also
holds for the lines that only keep a talk going: "Are you sure?", "Would you wait here for me?". On 40 such lines the
notes would have come 40 times, on 40 more 36 times. I tried a list of phrases that stop it. It worked on the 40 it was
written for and hardly at all on the next 40 (28 still came), so no list will do it. One plain part helps and costs
nothing: **the second half asks for a question** (a question mark, or a question word first). Of the 160 real questions
none is lost by it, and 21 of the 80 empty lines fall away.

What is left costs 40 to 70 words in a turn where nothing else was found. Whether it does harm is what V41's U counts:
a note's matter told though nobody asked. If U fails there, the second half goes, and the words of the first are
widened. The words alone find 28, 39, 15 and 10 of the four lists of 40.

**The thirteen notes of level 1 to 3, read by the Engine session (K880, 2026-12-25).** Ten stand. Three were not true to
their moment, and are mended after a second look at the wiki's pages:

- **Nepheli** had stopped calling Gideon father too early. While she sits heartsick her trust is gone and the word still
  slips out (`me_family_doubt`). That she has told him so comes when she is lord of the castle (`me_family_after`).
- **Rya** named Tanith as her mother before she had shown her true shape, and that is part of what she hides. Until then
  she speaks of the lady as the one she serves (`me_service`). After her own line of the true shape closes, she had
  nothing left to say of her mother. Now she has it at the hidden way and once she has forgotten (`me_mother`), and at
  her lowest she says that nobody ought to own her for a child (`me_mother_doubt`).
- **D** warned others not to listen to Rogier, which he doesn't do in the game. He grieves over him and holds him up as
  a warning (`me_rogier`).
