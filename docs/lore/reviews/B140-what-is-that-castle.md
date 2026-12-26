# B140: "What is that castle?"

Lore, 2026-12-26. Search words for the later lands, a field for them, and one rule in the pick (`unit_select.cpp`),
all in the Engine's files with its leave (K1018).

## What was wrong

The first lands were written first, and their places answer to plain words: Stormveil's lines to "castle" and "storm",
Limgrave's to "soldiers", Stormhill's to "tower". The later lands' lines are there and are good, but answer to their
names. So in Caelid "What is that castle on the shore?" brought Stormveil Castle, and nothing of Redmane Castle, to
people who live beside it. In Farum Azula "What is in the middle of the storm?" brought Stormveil again.

I wrote 72 questions about what one sees in nine later lands before looking at any line, and set half of them aside.

## The field and the rule

A place's entry, or a part of one, may hold `near`: one to eight words or phrases that find it **only while the two
stand in its own land**.

- A word that places of the land at hand answer to finds no place of another land. This holds for a `near` word and
  for a search word of one word, and also where the speaker can't tell of the place at hand: "that castle" is still
  not the one they know elsewhere.
- **The talk goes before the ground** (the Engine's first condition). Once a line names a place of another land, "that
  castle" may be there, and all is as it was.
- **Where the land isn't known, nothing changes** (its second condition): none read, only the nearest site of grace
  known, or the speaker met on other ground than their stage's.
- A longer phrase takes its word with it. "The Witchbane Ruins" are not the ruins at hand, whether or not the speaker
  has heard of them.
- The loader refuses `near` outside `places`, and a `near` word that is a search word of its unit already.

98 entries and parts in 15 lands have such words. Two of Stormhill's parts, the wolves and the giant above the
Stormgate, now count as sights of Limgrave too.

## One new entry

`places.altus.guard`: Leyndell's soldiers keep the roads of the Altus Plateau, up to the capital's walls, and knights in
gilded armour lead them. Nothing told of them. It stands on the plateau's page in the encyclopedia.

## Measured

139 talks for each half: each question put to the people who stand in that land.

| | First half, before | after | Half set aside, before | after |
|---|---|---|---|---|
| A place of the land at hand | 27 | 71 | 26 | 41 |
| A place of another land | 37 | 13 | 13 | 5 |
| Questions that find nobody a line (of 36) | 8 | 0 | 14 | 9 |

The half set aside was counted once when the words were first written, with 51 in the first row. The harm check below
then took out the widest words ("road", "tree", "knights"), and 41 is what is left. Two words were changed after I had
seen that half, so it isn't wholly unseen: "rot" was added for the Haligtree, and "giant" at Stormhill now finds its
line only there and in Limgrave.

**Harm**, over all 1,473 test questions, with people of five lands: 325 of 13,257 turns changed their lines. Limgrave
48 of 2,946, Liurnia 110, Caelid 112, the Hold 8, the Altus Plateau 47 of 1,473. In two of them a line that isn't a
place's gave way with a score that the talk itself had given it, both at "the queen of the lake's academy".

**Time:** no difference that can be measured. The places' words are read in full only when the talk names something
that stands in the land.

## Two faults found on the way

- The rule's own lookups counted as things that the question names, so people lost their notes on themselves (the smith
  at the Hold in 34 turns). It keeps a table of its own now.
- "Soldiers" also stands for "knight" and "guard", so "Where does a knight like you find his purpose?" brought the
  soldiers on the highway. Their words are now "the soldiers", "these soldiers" and so on.

## What is left

Nine questions of the half set aside still find nothing. Most ask about beings by their looks: the people with grey skin
and useless legs, the dolls with bows and blades, the snakes with men's heads, the people who blow bubbles. That is a
job of its own (B141).

## Checked

Two test cases (69 checks): the castle at hand, both of the Engine's conditions, the longer phrase, the place the
speaker can't tell of, and the loader's refusal. Lint, encyclopedia check and the full run are in the commit.
