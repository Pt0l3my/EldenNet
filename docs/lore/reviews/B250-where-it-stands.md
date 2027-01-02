# B250: lines that say where a place stands, and three more forms of the plain fact

2027-01-02. From V134. On `feat/lore`; V135 measures it.

## Seven lines that now name their land

V134 showed what a missing land costs. The question told a castle by its land, the search found the right line, and the
line named the castle alone. The smaller model didn't join the two, and took another castle from the news instead.

The lines on places were looked through for the same gap: a line of its own that says who holds or held a place, or what
happened there, and doesn't say in which land. These were reworded, and nothing else in them was changed.

| Line | Added |
|---|---|
| `places.altus.shaded_castle#lords` | on the Altus Plateau |
| `places.altus.shaded_castle#holder`, both versions | on the Altus Plateau |
| `places.caelid.redmane_castle#festival`, all three versions | in Caelid |
| `places.weeping_peninsula.headland#rising` | on the Weeping Peninsula |

Left as they were: lines whose name says the land (Volcano Manor on Mount Gelmir stands beside its own line), and lines
that name their land already.

## The plain fact in other words

`place_asked` (`src/en-core/src/speech/name_asked.cpp`) now also hears:

- **one word before the place**, out of a list of 33: "the ruined city in the clouds", "the old castle on the red hill";
- **a place told of by hearsay**, without a question: "I hear there is a village in the snow", "Somebody told me there's
  a mill by the river". The word of hearsay (hear, heard, told, say, says, said, rumour, tale) has to stand before
  "there", and the place right after it. "I heard there was a fight in the village by the sea" tells of a fight.

"There is a castle in the marsh" alone brings nothing: the Tarnished knows of it, and may well be looking at it.

## Checked

- Ten new ways of saying it, asked of 22 speakers: the fact comes 115 times of 220, and came never before. Of the
  105 others, 90 find a line on some place that may be meant, and 15 a line on churches or on great houses ("the
  sunken church in the lake", "the haunted house by the river").
- Ten lines that must bring nothing, asked of the same 22: none.
- The three batches of B247: 138, 129 and 0 facts, as before.
- The 13,450 test questions: no pick changed, and no fact came or went.
- The whole check: clang-cl clean, lint over 308 states with no error and the 62 warnings known before, 139 of 140 tests
  in the copy and the last one in the checkout. The unlock lists of 81 people changed by these seven lines alone.
- Tests: `test_name_asked.cpp` has the new forms and what must stay out. `tests/scenarios/talk/b250-hewg-forms.toml` and
  `b250-miriel-stands.toml` hold the built prompt.

## Still without the fact

- A person told of by where they are ("Who is the woman in the snow?"). V135 counts what the models say today.
- "Who lives in the small village by the swamp?": every one of the 22 speakers holds a line on some village or swamp.
