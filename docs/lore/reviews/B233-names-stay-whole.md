# B233: a name stays whole for the rest of the talk

2027-01-01, Lore. Three batches of talks after B232's. In the first (24 talks) the Tarnished asks for more without
naming anything: "Go on.", "Such as?", "I don't follow." In the second (24) they come back to an earlier subject:
"Back to the castle, who built it?" The third (12) was written after the mend, about things with names made of
everyday words.

## What was found

- **Asking for more already works.** Of 48 such turns 9 found nothing, eight of them after a first question that the
  character's own road answers and not the library (the festival, Destined Death, Those Who Live in Death, a
  character's own medallion).
- **A name was read whole in the newest line only.** "What is a Great Rune?" brings the Great Runes and not the coin
  (B228). But at the next question the same line, now an older one, was read word by word: the coin came in, and after
  two turns stood level with the thing asked for. It was the same with the kinds of place (B155): after "the Minor
  Erdtree Catacombs" came the Erdtree and grace, and after "the Old Altus Tunnel" the whole plateau.
- **A name that only an alias knows found nothing.** "What is the Flame of Ruin?" stands for the giants' flame, and
  since B228 its own wholeness hid that.
- **"Guards" was always soldiers.** "Who guards her?" brought each lord's soldiers, and lost whom it was about.
- **Castle Morne answered for Stormveil.** "Stormveil" stands for "castle", and so did Morne for everybody: after "Who
  holds Castle Morne?" the next question, "And Stormveil?", had Morne's line in the first place.
- **What was said before could outrank what is asked now.** "Are Radahn and Malenia brother and sister?", asked after
  a question on Radahn alone, brought four or five lines on Radahn, and in four of seven characters the line on what
  the two are to each other found no room.
- "Your general", "the prince", "that root" and "this hall" found nothing.

## What changed

- **The search** (`unit_select.cpp`): names are read whole in each line that the search reads, and a search word that an
  alias gives for such a name counts. Of the lines that the newest one names, what it says itself goes first; what was
  said before decides among equals.
- **Words:** "guards" finds the soldiers only as people ("the guards", "any guards", "who guards the gate"). "Your
  general" and "a general" are Radahn, "the prince" is Godwyn, "that root" and "these roots" are Deathroot. "This hall"
  and "this house" ask about the place one stands in. "Castle" is Morne's on the headland alone. "Radahn's sister" and
  its like find what the two are to each other, and "gravity sorcery" finds the sorcery of gravity.

## Measured, against B232

- **The 974 test talks** (3,476 later turns): in 115 the lines changed, 265 gone and 66 new; in 24 more only their
  order. All were read. Those gone are places and matters that nobody had asked about.
- **The twelve fresh talks** (36 later turns): the prompt held 180 lines there, and now 118.
- **Harm:** over the four usual sets of single questions, 214 turns in 54 questions of 21,740 changed, 15 in 4 of
  7,588, 60 in 6 of 20,429 and 72 in 6 of 5,862. All were read; most are Morne's line gone from questions on
  Stormveil. One costs something: "What happened between us in this hall?" now also brings a line on the place.
- **Time:** the 974 talks took 32.2 to 35.2 seconds before and 31.7 to 33.7 after, three runs each by turns (before
  the last change of the order, which adds no search).

Test case in `test_pick.cpp`; five test talks, `b233-whole-*`.
