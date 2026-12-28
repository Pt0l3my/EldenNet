# B201: more ways of asking about the place (2026-12-27)

24 everyday questions were put to 68 pairs of a speaker and a land. "Does anybody still live here?", "What is there to
see here?" and "Is there anything worth finding here?" brought no line at all for 54 of them, while "What is this
place?" brings lines for 49 of the 68. (Most of the rest are test states in which the person doesn't stand in that
land; Rennala and Shabriri do, and hold next to nothing on places by design.)

Forty wordings of such questions were then tried with eight speakers in seven lands, each at the place where they
stand. 29 of the forty brought no line of the library to any of the eight.

## What changed

- **29 phrases** more in `here` of `aliases.toml` (54 of 64 now): still live here, worth seeing here, what is nearby,
  so quiet here, went wrong here, about where we are and their like. Each brings what the speaker knows of the place
  they stand in.
- "What is this land?" and "Tell me about this land." are answered with the name of the Lands Between, like "What's
  this land called?".
- **A slip of B200's own mended.** "The area" was read as "the arena". The check of B200 had counted every word of the
  content files as known, those of the lists among them; the game counts only words of its texts. Asked of the game's
  own lists, 21 common words more were misread, among them area, class, buying, invited and vice. They stand in
  `as_typed` now (1,043 words).

## Checked

- Of the forty wordings three still bring no line of the library, on purpose: "What's over there?" points at
  something, "Why is everything broken?" has no line to it, and "Do you like it here?" asks for the person's own view,
  which their notes answer.
- Of 21,255 picks 13 change, all at one question: "Tell me everything you know about this land, from the beginning"
  now brings the lines on the land.
- Of the 63,428 English words tried only the eight left out on purpose are read as another.
- Two test talks: b201-around-kenneth_haight, b201-around-thops. All test talks pass.
- Full run of 2026-12-27: 137 of 137, 1,231 core cases, no lint error.
